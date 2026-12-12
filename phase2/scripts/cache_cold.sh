#!/bin/sh
set -e

vmtouch -e phase2/testfiles/test100MB.dat
vmtouch phase2/testfiles/test100MB.dat >> phase2/diagnostics/cache/cold_state.txt

