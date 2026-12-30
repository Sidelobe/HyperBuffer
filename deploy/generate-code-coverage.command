#!/bin/bash

cd -- "$(dirname "$BASH_SOURCE")"

rm -rf build/coverage
mkdir -p build
mkdir -p build/coverage
cd build/coverage

find . -maxdepth 10 -type f  \( -name \*.gcno -o -name \*.gcda \) -delete
 
cmake -DCMAKE_BUILD_TYPE=Release -DCODE_COVERAGE=yes ../../..
cmake --build . --target HyperBufferTest
./HyperBufferTest

cd ..
mkdir -p coverage-report

#REPORT_TOOL="LCOV"
REPORT_TOOL="GCOVR"

if [ "$REPORT_TOOL" == "LCOV" ]; then
  FILE=coverage-report/index.html
  lcov --zerocounters 
  lcov --directory coverage/CMakeFiles/HyperBufferTest.dir/ --directory ../../source  \
       --no-external --rc lcov_branch_coverage=1 --capture --output-file HyperBufferCoverage.info
  genhtml --rc genhtml_branch_coverage=1 HyperBufferCoverage.info -o coverage-report
fi

if [ "$REPORT_TOOL" == "GCOVR" ]; then
  FILE=coverage-report/coverage.htm
  gcovr -r ../.. -f ../../source --gcov-ignore-parse-errors=negative_hits.warn --exclude-unreachable-branches --exclude-throw-branches --merge-lines --html-details -o $FILE coverage
fi

if [ -f "$FILE" ]; then
  echo "HTML report generated in build/$FILE"
  open $FILE
else
  echo "ERROR: HTML report not generated"
fi

exit
