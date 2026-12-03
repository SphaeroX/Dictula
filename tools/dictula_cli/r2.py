"""Cloudflare R2 über die S3-API (SigV4, nur Standardbibliothek) für die Claude-Routine (Task_18).

Layout im Bucket (docs/adr/0001-r2-upload.md):
  inbox/JJJJ/MM/<stempel>_r<id>.md|.opus  – von der App hochgeladen
  results/JJJJ/MM/<stempel>_r<id>.md      – Ergebnis der Routine
  processed/JJJJ/MM/<stempel>_r<id>.json  – Marker „verarbeitet“
Zugang aus Umgebungsvariablen DICTULA_R2_ENDPOINT, _BUCKET, _ACCESS_KEY, _SECRET_KEY.
"""

import hashlib
import hmac
import json
import os
import urllib.parse
import urllib.request
import xml.etree.ElementTree as ET
from dataclasses import dataclass
from datetime import UTC, datetime

_UNRESERVED = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_.~"
EMPTY_SHA256 = hashlib.sha256(b"").hexdigest()


def _enc(s: str, keep_slash: bool) -> str:
    safe = _UNRESERVED + ("/" if keep_slash else "")
    return "".join(c if c in safe else "".join(f"%{b:02X}" for b in c.encode()) for c in s)


def sign_v4(
    *,
    method: str,
    host: str,
    path: str,
    query: dict[str, str] | None = None,
    headers: dict[str, str] | None = None,
    payload_sha256: str,
    access_key: str,
    secret_key: str,
    region: str = "auto",
    service: str = "s3",
    now: datetime | None = None,
) -> dict[str, str]:
    t = (now or datetime.now(UTC)).astimezone(UTC)
    date = t.strftime("%Y%m%d")
    amz_date = t.strftime("%Y%m%dT%H%M%SZ")
    allh = {k.lower(): v.strip() for k, v in (headers or {}).items()}
    allh.update({"host": host, "x-amz-content-sha256": payload_sha256, "x-amz-date": amz_date})
    names = sorted(allh)
    canonical_headers = "".join(f"{n}:{allh[n]}\n" for n in names)
    signed = ";".join(names)
    q = query or {}
    canonical_query = "&".join(f"{_enc(k, False)}={_enc(q[k], False)}" for k in sorted(q))
    creq = "\n".join(
        [method, _enc(path, True), canonical_query, canonical_headers, signed, payload_sha256]
    )
    scope = f"{date}/{region}/{service}/aws4_request"
    sts = "\n".join(
        ["AWS4-HMAC-SHA256", amz_date, scope, hashlib.sha256(creq.encode()).hexdigest()]
    )
    k = hmac.new(f"AWS4{secret_key}".encode(), date.encode(), hashlib.sha256).digest()
    for part in (region, service, "aws4_request"):
        k = hmac.new(k, part.encode(), hashlib.sha256).digest()
    sig = hmac.new(k, sts.encode(), hashlib.sha256).hexdigest()
    allh["authorization"] = (
        f"AWS4-HMAC-SHA256 Credential={access_key}/{scope}, SignedHeaders={signed}, Signature={sig}"
    )
    return allh


def parse_list(xml: bytes) -> tuple[list[str], str | None]:
    root = ET.fromstring(xml)
    ns = {"s3": root.tag.split("}")[0].strip("{")} if root.tag.startswith("{") else {}
    p = "s3:" if ns else ""
    keys = [e.text or "" for e in root.findall(f"{p}Contents/{p}Key", ns)]
    tok = root.find(f"{p}NextContinuationToken", ns)
    return keys, (tok.text if tok is not None else None)


@dataclass
class R2:
    endpoint: str
    bucket: str
    access_key: str
    secret_key: str

    def _req(self, method: str, key: str = "", query=None, body: bytes = b"", ctype: str = ""):
        u = urllib.parse.urlparse(self.endpoint)
        path = f"/{self.bucket}" + (f"/{key}" if key else "")
        extra = {"content-type": ctype} if ctype else {}
        h = sign_v4(
            method=method,
            host=u.netloc,
            path=path,
            query=query,
            headers=extra,
            payload_sha256=hashlib.sha256(body).hexdigest(),
            access_key=self.access_key,
            secret_key=self.secret_key,
        )
        qs = "&".join(
            f"{_enc(k, False)}={_enc(v, False)}" for k, v in sorted((query or {}).items())
        )
        url = f"{u.scheme}://{u.netloc}{_enc(path, True)}" + (f"?{qs}" if qs else "")
        h.pop("host")
        req = urllib.request.Request(
            url, data=body if method == "PUT" else None, method=method, headers=h
        )
        with urllib.request.urlopen(req, timeout=60) as rsp:  # noqa: S310 - feste https-Adresse aus Konfiguration
            return rsp.read()

    def list(self, prefix: str) -> list[str]:
        out: list[str] = []
        token = None
        while True:
            q = {"list-type": "2", "prefix": prefix}
            if token:
                q["continuation-token"] = token
            keys, token = parse_list(self._req("GET", query=q))
            out += keys
            if not token:
                return sorted(out)

    def get(self, key: str) -> bytes:
        return self._req("GET", key)

    def put(self, key: str, body: bytes, content_type: str = "application/octet-stream") -> None:
        self._req("PUT", key, body=body, ctype=content_type)


def config_from_env() -> R2:
    vals = {
        k: os.environ.get(f"DICTULA_R2_{k}", "").strip()
        for k in ("ENDPOINT", "BUCKET", "ACCESS_KEY", "SECRET_KEY")
    }
    missing = [k for k, v in vals.items() if not v]
    if missing:
        raise SystemExit(
            f"Fehlende Umgebungsvariablen: {', '.join('DICTULA_R2_' + m for m in missing)}"
        )
    return R2(vals["ENDPOINT"], vals["BUCKET"], vals["ACCESS_KEY"], vals["SECRET_KEY"])


def _marker_for(md_key: str) -> str:
    return "processed/" + md_key.removeprefix("inbox/").removesuffix(".md") + ".json"


def pending(bucket) -> list[str]:
    """Transkripte in inbox/ ohne Marker in processed/."""
    done = set(bucket.list("processed/"))
    return [k for k in bucket.list("inbox/") if k.endswith(".md") and _marker_for(k) not in done]


def mark_processed(bucket, md_key: str, result_key: str | None = None) -> None:
    marker = {
        "source": md_key,
        "result": result_key,
        "processed_at": datetime.now(UTC).isoformat(timespec="seconds"),
    }
    bucket.put(
        _marker_for(md_key), json.dumps(marker, ensure_ascii=False).encode(), "application/json"
    )
