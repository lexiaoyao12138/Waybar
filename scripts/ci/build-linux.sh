#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/../.."
export LC_ALL=C
export BUILD_JOBS="${BUILD_JOBS:-2}"
./scripts/build.sh
source /etc/os-release
name="waybar-lexiaoyao-linux-${ID}${VERSION_ID:-}-$(uname -m)"
out="$PWD/artifacts/linux"
stage=$(mktemp -d)
trap 'rm -rf -- "$stage"' EXIT
mkdir -p "$out" "$stage/$name" "$stage/test"
install -m755 build/waybar "$stage/$name/waybar-lexiaoyao"
strip --strip-unneeded "$stage/$name/waybar-lexiaoyao"
install -m644 LICENSE "$stage/$name/LICENSE"
install -m644 resources/lexiaoyao/icons/LICENSE.txt "$stage/$name/LICENSE-icons.txt"
tar -C "$stage" -czf "$out/$name.tar.gz" "$name"
(
  cd "$out"
  sha256sum "$name.tar.gz" > "$name.tar.gz.sha256"
  sha256sum -c "$name.tar.gz.sha256"
)
tar -C "$stage/test" -xzf "$out/$name.tar.gz"
bin="$stage/test/$name/waybar-lexiaoyao"
"$bin" --version
ldd "$bin" > "$stage/dependencies"
if grep 'not found' "$stage/dependencies"; then exit 1; fi
for resource in config.json style.css; do
  gresource extract "$bin" "/org/lexiaoyao/waybar/$resource" |
    cmp - "resources/lexiaoyao/$resource"
done
cp test/smoke/{lib.sh,config.jsonc,style.css} "$stage/test/"
# Arch 的 Sway 带有容器未授予的 CAP_SYS_NICE，无头测试使用不带文件能力的副本。
install -Dm755 "$(command -v sway)" "$stage/bin/sway"
cd "$stage/test"
runner=()
if (( EUID == 0 )); then
  chmod 711 "$stage"
  chown nobody "$stage/test"
  runner=(runuser -u nobody --)
fi
"${runner[@]}" env PATH="$stage/bin:$PATH" HOME="$PWD" WAYBAR_BIN="$bin" WAYBAR_SNAPSHOT_DIR="$PWD" \
  NO_AT_BRIDGE=1 GIO_USE_VFS=local dbus-run-session -- bash -e <<'SMOKE'
source ./lib.sh
smoke::setup
smoke::start_compositor
trap smoke::stop EXIT
smoke::launch_waybar "$PWD/config.jsonc" "$PWD/style.css"
smoke::assert_alive
smoke::assert_clean
test -s bar-0.png || { smoke::log; exit 1; }
smoke::assert_clean_exit
SMOKE
