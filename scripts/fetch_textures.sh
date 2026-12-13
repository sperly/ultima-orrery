#!/usr/bin/env bash
# Thin wrapper; the portable logic lives in fetch_textures.cmake (also usable on Windows).
exec cmake -P "$(dirname "$0")/fetch_textures.cmake"
