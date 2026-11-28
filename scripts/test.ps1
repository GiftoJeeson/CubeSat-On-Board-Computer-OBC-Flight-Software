# Build and run the unit tests
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror -Icore core/mode.c tests/test_mode.c -o tests/test_mode.exe
if ($LASTEXITCODE -ne 0) {
    Write-Host "BUILD FAILED"
    exit 1
}
.\tests\test_mode.exe
exit $LASTEXITCODE