#!/usr/bin/env bash
# Installs everything crash_analyzer needs to build and run:
#   - cmake / g++        : build system and compiler
#   - nlohmann-json3-dev  : JSON export (JSONExporter)
#   - libsqlite3-dev      : SQLite export (DBExporter, optional at build time
#                            but silently disabled without it)
#   - gdb                  : invoked at runtime by CoreFileParser to read core files
set -euo pipefail

sudo apt update
sudo apt install -y cmake g++ nlohmann-json3-dev libsqlite3-dev gdb