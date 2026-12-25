"""Render the reference driver's properties for exactly the requested scale."""

import os
import shutil
from pathlib import Path


def render(template, work, environ):
    prefix = "ldbc.snb.interactive."
    options = {
        "queryDir": str(work / "cypher") + "/",
        "endpoint": environ["BOLT_URL"],
        "thread_count": environ["THREADS"],
        "operation_count": environ["OPERATIONS"],
        "time_compression_ratio": environ["TCR"],
        "warmup": "0",
        "time_unit": "MICROSECONDS",
        "status": "5",
        "ignore_scheduled_start_times": "false",
        prefix + "updates_dir": str(work / "streams") + "/",
        prefix + "parameters_dir": str(work / "driver/parameters") + "/",
        prefix + "scale_factor": environ["SF"],
        prefix + "LdbcQuery14a_enable": "false",
        prefix + "LdbcQuery14b_enable": "false",
    }
    lines = []
    for line in template.splitlines():
        key = line.partition("=")[0].strip()
        if key in options:
            line = f"{key}={options.pop(key)}"
        lines.append(line)
    if options:
        raise ValueError(f"Missing driver properties: {list(options)}")
    return "\n".join(lines) + "\n"


if __name__ == "__main__":
    w = Path("work").resolve()
    template = (w / "impl/cypher/driver/benchmark.properties").read_text()
    config = render(template, w, os.environ)
    scale = (
        Path(os.environ["CACHE"])
        / "bin/configuration/ldbc/snb/interactive"
        / f"sf{os.environ['SF']}.properties"
    )
    shutil.copyfile(scale, "raw/scale.properties")
    for engine in ["pg", "neo"]:
        target = Path("raw") / f"snb-{engine}"
        target.mkdir()
        (target / "run.properties").write_text(config)
