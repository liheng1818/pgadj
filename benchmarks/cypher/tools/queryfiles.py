import re
from pathlib import Path

src = Path("work/impl/cypher/queries")
dst = Path("work/cypher")
dst.mkdir(exist_ok=True)
for f in src.glob("*.cypher"):
    (dst / f.name).write_text(
        re.sub(r"//[^\n]*|/\*[\s\S]*?\*/", "", f.read_text()).strip() + "\n"
    )
