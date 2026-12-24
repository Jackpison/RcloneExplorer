#!/bin/bash
# Puts the website together the way it is published, and checks it:
#   tools/checks/site.sh <new folder>
set -euo pipefail
cd "$(dirname "$0")/../.."
out=$1
mkdir -p "$out/img/remotes"
cp site/* "$out/"
cp docs/*.png docs/*.svg "$out/img/"
cp icons/remotes/*.png "$out/img/remotes/"
cp docs/Rclone-Explorer-Guide.pdf "$out/"
# the version and today's date go into the structured data and the sitemap, so
# search engines see the site is current
version=$(tr -d '[:space:]' < VERSION)
[[ "$version" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]] || { echo "bad VERSION"; exit 1; }
sed -i "s/__VERSION__/$version/g; s/__DATE__/$(date -u +%F)/g" "$out"/*.html "$out/sitemap.xml"
python3 tools/checks/site.py "$out"
