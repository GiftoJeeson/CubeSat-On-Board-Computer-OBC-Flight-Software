# Build and run all unit tests
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -Icore core/mode.c tests/test_mode.c -o tests/test_mode.exe
if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED: test_mode"; exit 1 }

gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -Icore core/packet.c tests/test_packet.c -o tests/test_packet.exe
if ($LASTEXITCODE -ne 0) { Write-Host "BUILD FAILED: test_packet"; exit 1 }

.\tests\test_mode.exe
if ($LASTEXITCODE -ne 0) { exit 1 }

.\tests\test_packet.exe
exit $LASTEXITCODE