#!/usr/bin/env bash

set -euo pipefail

HOST="${HOST:-127.0.0.1}"
PORT="${PORT:-8080}"
PATH_URL="${PATH_URL:-/}"
DURATION="${DURATION:-30s}"

BASE_URL="http://${HOST}:${PORT}${PATH_URL}"

if ! command -v wrk >/dev/null 2>&1; then
    echo "error: wrk is not installed or not found in PATH"
    echo "install example:"
    echo "  sudo apt update"
    echo "  sudo apt install wrk"
    exit 1
fi

echo "=========================================="
echo "myWebServer benchmark"
echo "target:   ${BASE_URL}"
echo "duration: ${DURATION}"
echo "=========================================="
echo

run_case() {
    local threads="$1"
    local connections="$2"

    echo
    echo "------------------------------------------"
    echo "wrk -t${threads} -c${connections} -d${DURATION} ${BASE_URL}"
    echo "------------------------------------------"
    wrk -t"${threads}" -c"${connections}" -d"${DURATION}" "${BASE_URL}"
}

run_case 2 100
run_case 4 500
run_case 8 1000

echo
echo "=========================================="
echo "metrics:"
echo "=========================================="
curl -s "http://${HOST}:${PORT}/metrics" || true
echo

