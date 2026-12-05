"""Minimal S-expression reader/writer for KiCad files (used by kicad_build.py)."""

import re

_TOKEN = re.compile(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+')


class Q(str):
    """A string that is written with quotes."""


def parse(text):
    stack = [[]]
    for tok in _TOKEN.findall(text):
        if tok == "(":
            stack.append([])
        elif tok == ")":
            done = stack.pop()
            stack[-1].append(done)
        elif tok.startswith('"'):
            raw = tok[1:-1]
            stack[-1].append(
                Q(re.sub(r"\\(.)", lambda m: "\n" if m.group(1) == "n" else m.group(1), raw))
            )
        else:
            stack[-1].append(tok)
    return stack[0]


def _atom(a):
    if isinstance(a, Q):
        escaped = a.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n")
        return '"' + escaped + '"'
    if isinstance(a, float):
        s = f"{a:.4f}".rstrip("0").rstrip(".")
        return "0" if s in ("-0", "") else s
    return str(a)


def dump(node, indent=0):
    if not isinstance(node, list):
        return _atom(node)
    simple = all(not isinstance(c, list) for c in node)
    if simple:
        return "(" + " ".join(_atom(c) for c in node) + ")"
    pad = "\t" * (indent + 1)
    parts = []
    head = []
    for c in node:
        if isinstance(c, list):
            break
        head.append(_atom(c))
    out = "(" + " ".join(head)
    for c in node[len(head) :]:
        parts.append("\n" + pad + dump(c, indent + 1))
    return out + "".join(parts) + "\n" + "\t" * indent + ")"


def children(node, name):
    return [c for c in node if isinstance(c, list) and c and c[0] == name]


def child(node, name):
    found = children(node, name)
    return found[0] if found else None
