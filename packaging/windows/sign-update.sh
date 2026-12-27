#!/usr/bin/env bash
# sign-update.sh KEY.pem FoliTeX-X.Y.Z-windows-x64.zip : writes the .sig file that the in-app updater checks.
# sign-update.sh KEY.pem : prints the public key for FOLITEX_UPDATE_KEY.
set -euo pipefail
key=$1
if (( $# == 1 )); then
    openssl pkey -in "$key" -pubout -outform DER | tail -c 64 | od -An -v -tx1 | tr -d ' \n'
    echo
    exit
fi
zip=$2
[[ ${zip##*/} =~ ^FoliTeX-([0-9]+\.[0-9]+\.[0-9]+)-windows-x64\.zip$ ]] || { echo "Unexpected file name: $zip" >&2; exit 1; }
version=${BASH_REMATCH[1]}
hash=$(sha256sum < "$zip" | cut -d' ' -f1)
# The signature is two numbers. Windows wants each as exactly 64 hexadecimal digits.
numbers=$(printf 'FoliTeX update 1\n%s\n%s\n' "$version" "$hash" | openssl dgst -sha256 -sign "$key" \
    | openssl asn1parse -inform DER | awk -F: '/INTEGER/ { print $NF }')
signature=
for number in $numbers; do
    number=$(printf '%64s' "$number" | tr ' A-F' '0a-f')
    signature+=${number: -64}
done
(( ${#signature} == 128 )) || { echo "Could not read the signature" >&2; exit 1; }
echo "$signature" > "$zip.sig"
echo "Wrote $zip.sig for version $version"
