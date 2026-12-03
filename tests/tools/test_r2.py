"""R2-Zugriff für die Claude-Routine (Task_18): SigV4 gegen AWS-Beispiele, Inbox-Logik mit Fake."""

import json
from datetime import UTC, datetime
from pathlib import Path

import pytest

from dictula_cli import r2

VEC = json.loads(
    (Path(__file__).resolve().parents[1] / "vectors/s3/sigv4_aws_examples.json").read_text("utf-8")
)


@pytest.mark.parametrize("case", VEC["cases"], ids=lambda c: c["name"])
def test_sigv4_matches_aws_examples(case) -> None:
    h = r2.sign_v4(
        method=case["method"],
        host=case["host"],
        path=case["path"],
        query=case["query"],
        headers=case["headers"],
        payload_sha256=case["payload_sha256"],
        access_key=VEC["access_key"],
        secret_key=VEC["secret_key"],
        region=VEC["region"],
        now=datetime(2013, 5, 24, tzinfo=UTC),
    )
    assert h["x-amz-date"] == VEC["amz_date"]
    assert f"Signature={case['signature']}" in h["authorization"]


def test_list_xml_parsing_with_continuation() -> None:
    xml = (
        '<?xml version="1.0"?><ListBucketResult xmlns="http://s3.amazonaws.com/doc/2006-03-01/">'
        "<IsTruncated>true</IsTruncated><Contents><Key>inbox/a.md</Key></Contents>"
        "<Contents><Key>inbox/a.opus</Key></Contents>"
        "<NextContinuationToken>tok/1</NextContinuationToken></ListBucketResult>"
    )
    keys, token = r2.parse_list(xml.encode())
    assert keys == ["inbox/a.md", "inbox/a.opus"]
    assert token == "tok/1"


class FakeBucket:
    def __init__(self, keys: dict[str, bytes]) -> None:
        self.objects = dict(keys)

    def list(self, prefix: str) -> list[str]:
        return sorted(k for k in self.objects if k.startswith(prefix))

    def get(self, key: str) -> bytes:
        return self.objects[key]

    def put(self, key: str, body: bytes, content_type: str = "") -> None:
        self.objects[key] = body


def test_inbox_lists_unprocessed_transcripts_and_mark() -> None:
    b = FakeBucket(
        {
            "inbox/2026/12/2026-12-03_081400Z_r000007.md": b"x",
            "inbox/2026/12/2026-12-03_081400Z_r000007.opus": b"a",
            "inbox/2026/12/2026-12-02_180300Z_r000006.md": b"y",
            "processed/2026/12/2026-12-02_180300Z_r000006.json": b"{}",
        }
    )
    assert r2.pending(b) == ["inbox/2026/12/2026-12-03_081400Z_r000007.md"]
    r2.mark_processed(b, "inbox/2026/12/2026-12-03_081400Z_r000007.md", "results/2026/12/x.md")
    assert r2.pending(b) == []
    marker = json.loads(b.objects["processed/2026/12/2026-12-03_081400Z_r000007.json"])
    assert marker["result"] == "results/2026/12/x.md"
    assert marker["source"] == "inbox/2026/12/2026-12-03_081400Z_r000007.md"


def test_config_from_env_requires_all(monkeypatch) -> None:
    for k in ("ENDPOINT", "BUCKET", "ACCESS_KEY", "SECRET_KEY"):
        monkeypatch.delenv(f"DICTULA_R2_{k}", raising=False)
    with pytest.raises(SystemExit):
        r2.config_from_env()


def test_cli_inbox_get_mark(monkeypatch, capsys, tmp_path) -> None:
    from dictula_cli import cli

    b = FakeBucket({"inbox/2026/12/x_r000001.md": "Text ä".encode()})
    monkeypatch.setattr(r2, "config_from_env", lambda: b)
    assert cli.main(["r2", "inbox"]) == 0
    assert capsys.readouterr().out.strip() == "inbox/2026/12/x_r000001.md"
    assert cli.main(["r2", "get", "inbox/2026/12/x_r000001.md"]) == 0
    assert capsys.readouterr().out.strip() == "Text ä"
    res = tmp_path / "r.md"
    res.write_text("Zusammenfassung", encoding="utf-8")
    assert cli.main(["r2", "put", "results/2026/12/x_r000001.md", str(res)]) == 0
    assert b.objects["results/2026/12/x_r000001.md"] == b"Zusammenfassung"
    assert (
        cli.main(
            ["r2", "mark", "inbox/2026/12/x_r000001.md", "--result", "results/2026/12/x_r000001.md"]
        )
        == 0
    )
    assert r2.pending(b) == []
