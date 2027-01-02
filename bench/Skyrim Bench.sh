#!/bin/bash
# In the Ports menu: the test bench. Waits for tests from the PC and plays them, until B is pressed (opensk-test/runner.sh).
exec bash "$(dirname "$(realpath "$0")")/opensk-test/runner.sh" keep