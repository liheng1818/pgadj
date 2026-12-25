"""Adapt Datagen BI batches to the columns consumed by the pinned v2 generator.

This is a workload-specific projection, never a replacement archive. CSV does not
contain the full history of implicit deletions. Only opt in for exploratory runs.
"""

import gzip
import os
from pathlib import Path

import duckdb

# Same 97% boundary as the upstream v2 scripts, in UTC milliseconds.
BOUNDARY = 1354157568000
KEYS = {
    "Person": "id",
    "Comment": "id",
    "Post": "id",
    "Forum": "id",
    "Person_knows_Person": "Person1Id,Person2Id",
    "Person_likes_Post": "PersonId,PostId",
    "Person_likes_Comment": "PersonId,CommentId",
    "Forum_hasMember_Person": "ForumId,PersonId",
}
AUX = [
    "Forum_hasTag_Tag",
    "Comment_hasTag_Tag",
    "Post_hasTag_Tag",
    "Person_hasInterest_Tag",
    "Person_workAt_Company",
    "Person_studyAt_University",
]


def fields(path):
    with gzip.open(next(path.rglob("*.gz")), "rt") as f:
        return f.readline().strip().split("|")


def csv_view(path):
    select = []
    for col in fields(path):
        value = f'"{col}"'
        if col in ("creationDate", "deletionDate"):
            value = f'epoch_ms("{col}"::timestamptz)'
        elif col == "birthday":
            value = "epoch_ms(birthday::date)"
        elif col.lower().endswith("id") or col in ("length", "classYear", "workFrom"):
            value += "::bigint"
        select.append(f'{value} AS "{col}"')
    return f"""SELECT {",".join(select)} FROM read_csv('{path}/**/*.gz',
    delim='|',header=true,all_varchar=true,quote='',escape='',parallel=false)"""


def convert(root, factors, output):
    con = duckdb.connect()
    con.execute("SET timezone='UTC';SET threads=2; SET preserve_insertion_order=false")
    con.execute("SET memory_limit=?", [os.getenv("CONVERT_MEMORY", "2300MB")])
    con.execute("SET temp_directory='work/projection-tmp'")
    for name in [*KEYS, *AUX]:
        print("Projecting", name, flush=True)
        target = output / "composite-merged-fk/dynamic" / name
        target.mkdir(parents=True)
        snap = root / "initial_snapshot/dynamic" / name
        ins = root / "inserts/dynamic" / name
        if fields(snap) != fields(ins):
            raise ValueError(name)
        con.execute(
            f"CREATE OR REPLACE VIEW src AS {csv_view(snap)} UNION ALL {csv_view(ins)}"
        )
        query = "SELECT * FROM src"
        if name in KEYS:
            key = KEYS[name]
            deleted = root / "deletes/dynamic" / name
            con.execute(f"CREATE OR REPLACE VIEW del AS {csv_view(deleted)}")
            duplicate = con.execute(
                f"SELECT {key} FROM del GROUP BY {key} HAVING count(*)>1 LIMIT 1"
            ).fetchone()
            if duplicate:
                raise ValueError(f"Ambiguous {name} delete: {duplicate}")
            query = f"SELECT s.*,d.deletionDate,d.deletionDate IS NOT NULL AS explicitlyDeleted FROM src s LEFT JOIN del d USING ({key})"
            if name == "Person":
                # Person lifetimes are present at millisecond resolution in the factors.
                query = f"""SELECT s.*,epoch_ms(f.deletionDate) AS deletionDate,d.id IS NOT NULL AS explicitlyDeleted
    FROM src s LEFT JOIN del d USING(id)
    LEFT JOIN read_parquet('{factors}/personNumFriends/*.parquet') f USING(id)"""
            if name == "Person_knows_Person":
                # Path curation needs the graph at the boundary. Earlier friendship
                # deletions are only dated by day. They are never timed update events.
                query = f"""SELECT s.*,coalesce(d.deletionDate,
     CASE WHEN epoch_ms(f.deletionDay)<{BOUNDARY} THEN epoch_ms(f.deletionDay) END) AS deletionDate,
     (d.deletionDate IS NOT NULL OR epoch_ms(f.deletionDay)<{BOUNDARY}) AS explicitlyDeleted
     FROM src s LEFT JOIN del d USING({key})
     LEFT JOIN read_parquet('{factors}/personKnowsPersonDays/*.parquet') f USING({key})"""
        path = target / "events.parquet"
        n = con.execute(
            f"COPY ({query}) TO '{path}' (FORMAT parquet,COMPRESSION snappy)"
        ).fetchone()[0]
        if name in KEYS:
            expected = con.execute("SELECT count(*) FROM del").fetchone()[0]
            actual = con.execute(
                f"SELECT count(*) FROM '{path}' WHERE explicitlyDeleted AND deletionDate>{BOUNDARY}"
            ).fetchone()[0]
            if actual != expected:
                raise ValueError(f"Delete count for {name}: {actual} vs {expected}")
            if (
                name in ["Person", "Person_knows_Person"]
                and n != con.execute("SELECT count(*) FROM src").fetchone()[0]
            ):
                raise ValueError(f"Invalid factor join {name}")
        print(name, n, flush=True)
    con.close()


if __name__ == "__main__":
    convert(
        Path("work/source/snapshot").resolve().parent,
        Path("work/source/factors"),
        Path("work/projection"),
    )
