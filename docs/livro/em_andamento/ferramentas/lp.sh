S="/c/Users/espir/AppData/Local/Temp/claude/1d1af53b7011b5f4/3562dc05-ea94-48c8-ae78-33f7a461efce/scratchpad"
cmake --build out/lp_alone --config Release --target $1 -- -v:q -nologo 2>&1 | grep -E "error|C4[0-9]+.*(Gtao|ProbeGrid|gi_probes)" | head -20
LP_TEST_OUTPUT_DIR="$(cygpath -m "$S")" "out/lp_alone/tests/Release/$1.exe"
