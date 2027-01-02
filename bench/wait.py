# Stands in for install.py on the installer's screen while the bench has nothing to do (runner.sh). B ends it.
import os
import pathlib
import time

jobs = pathlib.Path(os.environ["OSK_BENCH_JOBS"])
print("note Waiting for the next test from the PC.||B: back to the menu", flush=True)
print("done 1", flush=True)
while not any(jobs.glob("*/ready")) and not (jobs / "stop").exists():
    time.sleep(1)
(pathlib.Path(os.environ["KES_DATA"]) / "go").touch()