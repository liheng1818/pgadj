import gzip
import hashlib
import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

import download_v2 as dl
from tools.driver_config import render
from tools.make_snb import E, labs
from tools.valid import diff


class Inputs(unittest.TestCase):
    def test_archives(self):
        for sf, count in [(1, 3), (10, 13), (100, 68)]:
            files = dl.manifest(sf)["files"]
            self.assertEqual(sum(len(file["parts"]) for file in files), count)
            self.assertEqual(len(files), 2 if sf == 100 else 3)
            for file in files:
                self.assertIn(f"sf{sf}", file["name"])
                self.assertEqual(
                    sum(part["size"] for part in file["parts"]), file["size"]
                )
                for i, part in enumerate(file["parts"]):
                    self.assertEqual(
                        part["name"],
                        file["name"]
                        + (f".part{i:03d}" if len(file["parts"]) > 1 else ""),
                    )
                    self.assertRegex(part["sha256"], "^[0-9a-f]{64}$")

    def test_verified_resume(self):
        def item(name, data):
            return dict(
                name=name, size=len(data), sha256=hashlib.sha256(data).hexdigest()
            )

        spec = item("sample", b"abcdef")
        spec["parts"] = [item("left", b"abc"), item("right", b"def")]

        def mock_curl(args, stdout, **kw):
            self.assertTrue(args[-1].endswith("sf10/right"))
            stdout.write(b"def")

        with (
            tempfile.TemporaryDirectory() as tmp,
            patch("download_v2.subprocess.run", side_effect=mock_curl),
        ):
            root = Path(tmp)
            (root / "sample.partial").write_bytes(b"abc???")
            dest = dl.fetch(root, 10, spec)
            self.assertEqual(dest.read_bytes(), b"abcdef")
            dest.write_bytes(b"abcdeg")
            with self.assertRaises(IOError):
                dl.fetch(root, 10, spec)

    def test_properties(self):
        keys = "queryDir endpoint thread_count operation_count time_compression_ratio warmup time_unit status ignore_scheduled_start_times".split()
        keys += [
            "ldbc.snb.interactive." + s
            for s in [
                "updates_dir",
                "parameters_dir",
                "scale_factor",
                "LdbcQuery14a_enable",
                "LdbcQuery14b_enable",
            ]
        ]
        base = "\n".join(k + " = true" for k in keys) + "\nunchanged=yes"
        for sf in ["1", "10", "100"]:
            text = render(
                base,
                Path("work"),
                dict(
                    BOLT_URL="local", THREADS="4", OPERATIONS="1800", TCR="0.28", SF=sf
                ),
            )
            self.assertIn("scale_factor=" + sf + "\n", text)
            self.assertIn("unchanged=yes", text)
            self.assertEqual(text.count("14a_enable=false"), 1)
            self.assertIn("ignore_scheduled_start_times=false", text)

    def test_checks(self):
        record = {"k": "IC1", "rows": [[1], [2]]}
        self.assertEqual(diff(record, dict(record, rows=[[2], [1]])), "DIFF")
        self.assertEqual(diff(record, {}), "-")
        self.assertEqual(diff(record, {"error": "failed"}), "ERROR")
        self.assertEqual(diff(record, record), "SAME")


class Snapshot(unittest.TestCase):
    def test_graph_conversion(self):
        # Construct an intentionally non-numeric input order. Verify dense IDs in
        # both engines and two input shards per label, including a 64-bit key.
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            edge = root / "edge"
            subprocess.run(
                ["g++", "-std=c++17", "-O1", "tools/edge.cc", "-lz", "-o", edge],
                check=True,
            )
            base = root / "work/source/snapshot"
            ids = [2**44, 2]
            for t in set(row[0] for row in E):
                folder = base / ("dynamic" if t not in labs[4:] else "static") / t
                folder.mkdir(parents=True)
                for j, key in enumerate(ids):
                    cols = {}
                    if t in labs:
                        cols["id"] = key
                    if t in ("Place", "Organisation"):
                        cols["type"] = "City" if t == "Place" else "Company"
                    if t == "Person":
                        cols.update(language="en;zh", birthday="1980-01-01")
                    for name, _, u, a, v, b, attr in E:
                        if name != t:
                            continue
                        cols[a] = key
                        cols[b] = key
                        if attr:
                            cols[attr] = (
                                "2012-01-01T00:00:00.075+00:00"
                                if attr == "creationDate"
                                else 2010
                            )
                    with gzip.open(folder / f"part-{j}.csv.gz", "wt") as file:
                        file.write(
                            "|".join(cols)
                            + "\n"
                            + "|".join(map(str, cols.values()))
                            + "\n"
                        )
            env = dict(os.environ, SF="100", EDGE_BIN=str(edge), CONVERT_MEMORY="256MB")
            subprocess.run(
                [sys.executable, Path("tools/make_snb.py").resolve()],
                cwd=root,
                env=env,
                check=True,
            )
            out = root / "work/sf"
            info = json.loads((out / "counts.json").read_text())
            self.assertEqual((info["vertices"], info["edges"]), (16, 46))
            self.assertEqual(
                (out / "v.csv").read_text().splitlines()[0].split("|")[:4],
                ["1", "Person", "1", "2"],
            )
            pg = [
                row.split("|") for row in (out / "allpg.csv").read_text().splitlines()
            ]
            neo = [
                row.split("|")
                for i in range(23)
                for row in (out / f"e{i}.csv").read_text().splitlines()
            ]
            self.assertCountEqual([r[:4] for r in pg], [r[:3] + r[4:] for r in neo])
            self.assertIn(["1", "1", "1", "1325376000075"], [r[:4] for r in pg])


if __name__ == "__main__":
    unittest.main()
