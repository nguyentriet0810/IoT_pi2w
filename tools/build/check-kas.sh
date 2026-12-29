#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Check merged kas configurations without fetching or checking out layer repositories.
set -euo pipefail
cd "$(dirname "$0")/../.."
check_config() {
    kas dump --format json --skip finish_setup_repos --skip repos_checkout \
        --skip repos_check_signatures "$1" | python3 -c '
import json, re, sys
cfg = json.load(sys.stdin)
if cfg["target"] != sys.argv[1] or cfg["machine"] != "raspberrypi0-2w-64":
    sys.exit("Unexpected image or machine")
for name, repo in cfg["repos"].items():
    if name != "box1" and not re.fullmatch("[a-f0-9]{40}", repo.get("commit", "")):
        sys.exit(f"Unpinned layer: {name}")
print(cfg["target"], "OK")
' "$2"
}
check_config kas/box1.yml box1-bringup-image
check_config kas/box1.yml:kas/lab.yml:kas/rtc.yml:kas/sd-spi.yml box1-bringup-image
check_config kas/box1.yml:kas/dev.yml box1-dev-image
check_config kas/box1.yml:kas/production.yml:kas/release.yml box1-production-image
