#!/bin/bash
# Run on the tablet with a local image that matches Tb710fuIrisInputs.h.
set -euo pipefail
cd "$(dirname "$0")"
header=../../package/Tb710fuIris/Tb710fuIrisInputs.h
expected=$(sed -n '/^#define TB710FU_IRIS_SHA256 /,/^}/p' "$header" |
    grep -Eo '0x[[:xdigit:]]{2}' | cut -c3-4 | tr -d '\n')
[[ ${#expected} == 64 ]] || exit 1
dir=/private/var/firmware/qcom/sm8650/xiaoxin/gt
dest="$dir/vpu33_4v.mbn"
grep -Fqx "#define TB710FU_IRIS_VFS_PATH \"$dest\"" "$header"
verify() {
    [[ -f "$1" && ! -L "$1" ]] && [[ $(shasum -a 256 < "$1" | awk '{print $1}') == "$expected" ]]
}
if [[ -e "$dest" || -L "$dest" ]]; then
    verify "$dest" || { echo "Unexpected existing firmware. Preserving it." >&2; exit 1; }
    echo "Runtime firmware already verified"
    exit 0
fi
source_image=${1:?pass the absolute path to the pinned VPU image}
[[ $source_image == /* ]] && verify "$source_image" || { echo "Invalid runtime firmware" >&2; exit 1; }
sudo mkdir -p "$dir"
stage=$(sudo mktemp "$dir/.vpu33.XXXXXXXX")
trap 'sudo unlink "$stage"' EXIT
sudo install -o root -g wheel -m 0644 "$source_image" "$stage"
verify "$stage" || exit 1
sudo ln -h "$stage" "$dest"
verify "$dest"
echo "Runtime firmware installed and verified"
