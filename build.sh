#!/bin/bash
set -e
cd "$(dirname "$0")"
exec bash ./build_unix.sh macos "$@"
