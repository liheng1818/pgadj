"""5-second cgroup v2 and per-CPU samples. Blank cgroup metrics on other hosts."""

import csv
import os
import time
from pathlib import Path

cpus = sorted(os.sched_getaffinity(0))
fields = "user nice system idle iowait irq softirq steal".split()


def kv(name):
    try:
        return {
            key: int(v)
            for key, v in (
                line.split()
                for line in (Path("/sys/fs/cgroup") / name).read_text().splitlines()
            )
        }
    except OSError:
        return {}


def current():
    stat = {
        line.split()[0]: line.split()[1:9]
        for line in Path("/proc/stat").read_text().splitlines()
        if line.startswith("cpu")
    }
    cpu = kv("cpu.stat")
    mem = kv("memory.stat")
    return [
        time.time(),
        cpu.get("usage_usec"),
        cpu.get("throttled_usec"),
        mem.get("anon"),
        mem.get("file"),
        kv("memory.events").get("oom_kill"),
        *[v for i in cpus for v in stat[f"cpu{i}"]],
    ]


with open("raw/system.csv", "x") as f:
    w = csv.writer(f)
    w.writerow(
        [
            "ts",
            "used_us",
            "throttle_us",
            "anon",
            "file",
            "oom",
            *[f"cpu{i}_{k}" for i in cpus for k in fields],
        ]
    )
    while True:
        w.writerow(current())
        f.flush()
        if Path("work/stop.monitor").exists():
            break
        time.sleep(1 if os.getenv("SMOKE") == "1" else 5)
