import glob
import json
import sys


def load(path):
    return {(r["k"], r["i"]): r for line in open(path) if (r := json.loads(line))}


def normalize(r):
    def norm(x):
        return sorted(map(norm, x), key=str) if isinstance(x, list) else x

    return [[norm(item) for item in row] for row in r]


def diff(a, b):
    if "error" in a or "error" in b:
        return "ERROR"
    if not a or not b:
        return "-"
    if normalize(a["rows"]) != normalize(b["rows"]):
        return "DIFF"
    if a["k"].startswith("INS"):
        return "EXEC"
    return "SAME" if a["rows"] else "EMPTY"


if __name__ == "__main__":
    files = sys.argv[1:] or sorted(glob.glob("raw/pre-*.jsonl"))
    ds = [load(f) for f in files]
    for key in dict.fromkeys(k for d in ds for k in d):
        x = [d.get(key, {}) for d in ds]
        print(
            key[0],
            key[1],
            diff(*x) if len(ds) == 2 else "",
            *[
                "- "
                if not d
                else str(len(d.get("rows", [])))
                + "@"
                + str(round(d["ms"]))
                + " "
                + d.get("error", "").split("\n")[0][:104]
                for d in x
            ],
        )
    if (
        len(ds) != 2
        or len(ds[0]) != 38
        or ds[0].keys() != ds[1].keys()
        or any(diff(ds[0][key], ds[1][key]) in ("DIFF", "ERROR", "-") for key in ds[0])
    ):
        raise SystemExit("Preflight mismatch. See raw/preflight.txt")
