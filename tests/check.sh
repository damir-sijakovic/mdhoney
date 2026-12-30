#!/usr/bin/env bash
# Smoke tests: option handling, and rendering the samples to images.
# Usage: tests/check.sh path/to/mdhoney   (or "make check")
# Rendering needs a display. Without one, the tests start a virtual one with xvfb-run.
set -uo pipefail
bin=$(readlink -f "$1")
cd "$(dirname "$(readlink -f "$0")")/.."

if [[ -z ${DISPLAY:-}${WAYLAND_DISPLAY:-} ]]; then
    command -v xvfb-run >/dev/null || { echo "check.sh: no display, and xvfb-run not found" >&2; exit 1; }
    exec xvfb-run -a -s "-screen 0 1280x1024x24" "$0" "$bin"
fi

tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
failed=0
pass() { echo "ok    $1"; }
fail() { echo "FAIL  $1"; sed 's/^/      /' "$tmp/log"; failed=1; }

# expect <description> <exit code> <text in output> <arguments...>
expect() {
    local what=$1 code=$2 text=$3 got=0
    shift 3
    timeout 30 "$bin" "$@" >"$tmp/log" 2>&1 || got=$?
    if [[ $got == "$code" ]] && grep -qF -- "$text" "$tmp/log"; then pass "$what"; else
        echo "exit code $got, expected $code" >>"$tmp/log"
        fail "$what"
    fi
}

# render <name> <arguments...>: must write a PNG that isn't blank (a blank page compresses to very little).
render() {
    local name=$1 got=0 out=$tmp/$1.png
    shift
    timeout 30 "$bin" "$@" --size 600x800 --png "$out" >"$tmp/log" 2>&1 || got=$?
    if [[ $got == 0 && $(head -c 8 "$out" 2>/dev/null | od -An -tx1 | tr -d ' \n') == 89504e470d0a1a0a \
          && $(stat -c %s "$out") -gt 2000 ]]; then pass "render $name"; else
        echo "exit code $got" >>"$tmp/log"
        fail "render $name"
    fi
}

version=$(cat VERSION)
: >"$tmp/log"
if grep -qF "## [$version]" CHANGELOG.md; then pass "changelog has $version"; else fail "changelog has $version"; fi
if grep -qF "<release version=\"$version\"" resources/*.metainfo.xml; then pass "metainfo has $version"; else
    fail "metainfo has $version"; fi

expect "--version" 0 "mdhoney $version" --version
expect "--help" 0 "usage: mdhoney" --help
expect "bad --zoom" 2 "--zoom" --zoom abc
expect "trailing junk in --zoom" 2 "--zoom" --zoom 1.5x
expect "bad --scroll" 2 "--scroll" --scroll abc
expect "bad --size" 2 "--size" --size 900
expect "negative --size" 2 "--size" --size -5x100
expect "missing value" 2 "needs a value" --zoom
expect "unknown option" 2 "unknown option" --drak
expect "unwritable --png" 1 "failed to save" --png "$tmp/no/such/dir/x.png"

render welcome
render sample samples/sample.md
render second samples/second.md
# Remembered choices must not change --png images.
mkdir -p "$tmp/config/mdhoney"
printf 'theme=dark\ngrayscale=yes\n' >"$tmp/config/mdhoney/settings"
XDG_CONFIG_HOME=$tmp/config render saved-dark samples/sample.md
if cmp -s "$tmp/sample.png" "$tmp/saved-dark.png"; then pass "--png ignores saved choices"; else
    fail "--png ignores saved choices"; fi
render light samples/sample.md --light
if cmp -s "$tmp/sample.png" "$tmp/light.png"; then pass "--png defaults to light"; else
    fail "--png defaults to light"; fi
render system samples/sample.md --system
render dark samples/sample.md --dark
render grayscale samples/sample.md --grayscale
render serif-zoom samples/sample.md --serif --zoom 1.5
render heading "samples/sample.md#tables"
render find samples/sample.md --find honey

# Options and positions must have a visible effect.
for name in dark grayscale serif-zoom heading find; do
    if [[ -f $tmp/$name.png ]] && ! cmp -s "$tmp/sample.png" "$tmp/$name.png"; then
        pass "$name differs from plain"; else fail "$name differs from plain"; fi
done

# Web images, from a server on this machine.
if command -v curl >/dev/null && command -v python3 >/dev/null; then
    mkdir "$tmp/downloads"
    export TMPDIR=$tmp/downloads no_proxy=127.0.0.1
    python3 tests/web_server.py samples/images >"$tmp/requests" 2>/dev/null &
    server=$!
    trap 'kill $server 2>/dev/null; rm -rf "$tmp"' EXIT
    for _ in $(seq 50); do [[ -s $tmp/requests ]] && break; sleep 0.1; done
    url=http://127.0.0.1:$(head -1 "$tmp/requests")
    echo "![A bee]($url/bee.png) and text ![A bee]($url/bee.png)" >"$tmp/web.md"
    echo "![A bee]($PWD/samples/images/bee.png) and text ![A bee]($PWD/samples/images/bee.png)" >"$tmp/local.md"
    echo "![A bee]($url/gone.png) and text" >"$tmp/gone.md"

    render web-off "$tmp/web.md"
    if [[ $(wc -l <"$tmp/requests") == 1 ]]; then pass "--png doesn't use the web by itself"; else
        fail "--png doesn't use the web by itself"; fi
    render web-on "$tmp/web.md" --web-images
    render web-local "$tmp/local.md"
    if cmp -s "$tmp/web-on.png" "$tmp/web-local.png"; then pass "web image looks like the local one"; else
        fail "web image looks like the local one"; fi
    render web-gone "$tmp/gone.md" --web-images
    if ! cmp -s "$tmp/web-gone.png" "$tmp/web-off.png"; then pass "failed download shows a message"; else
        fail "failed download shows a message"; fi
    if [[ $(grep -c '^/bee.png' "$tmp/requests") == 1 ]]; then pass "image used twice downloads once"; else
        fail "image used twice downloads once"; fi
    if [[ -z $(ls -A "$TMPDIR") ]]; then pass "downloads are deleted at the end"; else
        fail "downloads are deleted at the end"; fi
else
    echo "skip  web images (needs curl and python3)"
fi

if [[ $failed == 0 ]]; then echo "All tests passed."; else echo "Some tests failed."; fi
exit $failed
