#!/bin/sh
set -e

vmtouch -t phase2/testfiles/test100MB.dat
vmtouch phase2/testfiles/test100MB.dat >> phase2/diagnostics/cache/warm_state.txt
