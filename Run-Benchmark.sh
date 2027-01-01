#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
exe=./cebenchmark
if [[ ! -x "$exe" ]]; then
  if [[ -x build/cebenchmark ]]; then exe=./build/cebenchmark
  elif [[ -x build-gl/cebenchmark ]]; then exe=./build-gl/cebenchmark
  else echo "Build the benchmark first (see README.md)."; exit 1; fi
fi
if (( $# )); then exec "$exe" "$@"; fi
echo "CITY EVOLUTION BENCHMARK 0.1"
echo "Compiled APIs: $("$exe" --list-apis)"
read -rp "API [gl]: " api; api=${api:-gl}
read -rp "Profile [low/standard, default standard]: " profile; profile=${profile:-standard}
read -rp "Resolution [1280x720]: " resolution; resolution=${resolution:-1280x720}
read -rp "Environment label [native Linux]: " label; label=${label:-native Linux}
mkdir -p results
exec "$exe" --api "$api" --profile "$profile" --resolution "$resolution" --label "$label" --output "results/CE-$(date +%Y%m%d-%H%M%S).json"
