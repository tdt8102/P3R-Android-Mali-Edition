#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cc -Wall -Werror -Wno-unused-function -g -fsanitize=address -no-pie \
    -I../../dm -I../../dm/third_party/vulkan-headers/include probe.c -l:libvulkan.so.1 -o "$tmp/probe"
export VK_ICD_FILENAMES="${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/lvp_icd.json}"
"$tmp/probe"
