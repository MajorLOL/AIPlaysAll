#!/bin/sh
# Gets espp (https://github.com/esp-cpp/espp, MIT) into the folder "espp", at
# the version that this firmware is made with, and only the parts that it needs.
set -eu
cd "$(dirname "$0")"
VERSION=b598ae71ce8b17dab7cacbd73c1251c079b37d43

if [ ! -d espp/.git ]; then
    git init -q espp
    git -C espp remote add origin https://github.com/esp-cpp/espp.git
fi
git -C espp fetch -q --depth 1 origin "$VERSION"
git -C espp -c advice.detachedHead=false checkout -q "$VERSION"
git -C espp submodule update -q --init --depth 1 \
    components/esp-nimble-cpp components/format/detail/fmt components/cli/detail/cli
echo "espp is at $VERSION"
