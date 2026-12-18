#!/bin/sh
# macOS / Linux: curl -fsSL https://f.trah.cn/pingkk.sh | sh
set -eu

fail() {
    printf '安装失败：%s\n' "$*" >&2
    exit 1
}

for tool in curl uname mktemp awk sed tr install id; do
    command -v "$tool" >/dev/null 2>&1 || fail "缺少 $tool，请先通过系统包管理器安装。"
done

system=$(uname -s)
machine=$(uname -m)
case "$system" in
    Darwin)
        # Rosetta 下也优先使用 Apple Silicon 原生版本。
        if [ "$(sysctl -n hw.optional.arm64 2>/dev/null || true)" = 1 ]; then
            machine=arm64
        fi
        platform=macos
        case "$machine" in
            arm64|aarch64) arch=arm64 ;;
            x86_64|amd64) arch=amd64 ;;
            *) fail "暂不支持 macOS 架构 $machine。" ;;
        esac
        # 优先拉取独立 CLI 包（package_type=other）；旧版本会自动回退到内置 CLI 的 gui.zip。
        package_type=other
        [ -x /usr/bin/ditto ] || fail '缺少 /usr/bin/ditto。'
        ;;
    Linux)
        platform=linux
        case "$machine" in
            x86_64|amd64) arch=amd64 ;;
            aarch64|arm64) arch=arm64 ;;
            i386|i486|i586|i686) arch=x86 ;;
            *) fail "暂不支持 Linux 架构 $machine。" ;;
        esac
        package_type=tar.gz
        command -v tar >/dev/null 2>&1 || fail '缺少 tar。'
        if command -v ldd >/dev/null 2>&1 && ldd --version 2>&1 | awk '/musl/ { found=1 } END { exit !found }'; then
            fail '发布包需要 glibc 2.28 及以上，不能直接用于 Alpine / musl 系统。'
        fi
        ;;
    *) fail "暂不支持系统 $system。" ;;
esac

if command -v sha256sum >/dev/null 2>&1; then
    hash_tool=sha256sum
elif command -v shasum >/dev/null 2>&1; then
    hash_tool=shasum
else
    fail '缺少 SHA256 校验工具，请安装 sha256sum 或 shasum。'
fi

if [ -n "${PINGKK_PREFIX:-}" ]; then
    prefix=$PINGKK_PREFIX
elif [ "$(id -u)" -eq 0 ]; then
    prefix=/usr/local
else
    [ -n "${HOME:-}" ] || fail '无法确定用户目录，请设置 PINGKK_PREFIX 指定安装目录。'
    prefix=$HOME/.local
fi
case "$prefix" in
    /*) ;;
    *) fail 'PINGKK_PREFIX 必须是绝对路径。' ;;
esac
mkdir -p "$prefix/bin" "$prefix/share/pingkk/licenses" ||
    fail "无法写入安装目录 $prefix，请使用 PINGKK_PREFIX 指定当前用户可写的目录。"
work_dir=$(mktemp -d "$prefix/share/pingkk/.install.XXXXXXXX") ||
    fail "无法在 $prefix/share/pingkk 创建临时目录，请检查目录权限。"
trap 'rm -rf "$work_dir"' EXIT
trap 'exit 1' HUP INT TERM

check_url="https://update.trah.cn/v1/updates/check?app_key=pingkk&platform=${platform}&arch=${arch}&channel=stable&package_type=${package_type}&current_version=0.0.0"
printf '正在查询最新版本（update.trah.cn）…\n'
curl --proto '=https' --proto-redir '=https' -fsSL \
    --connect-timeout 10 --max-time 15 \
    -o "$work_dir/check.json" "$check_url" || fail '无法连接更新服务器（update.trah.cn），请检查网络连接。'

if command -v python3 >/dev/null 2>&1; then
    python3 - "$work_dir/check.json" "$work_dir/meta.txt" <<'PY' || fail '更新服务器返回的数据格式不正确。'
import json, sys
with open(sys.argv[1], 'r', encoding='utf-8') as f:
    data = json.load(f)
if not isinstance(data, dict):
    raise SystemExit(1)
asset = data.get('asset') if isinstance(data.get('asset'), dict) else {}
fields = [
    str(data.get('latest_version') or '').strip(),
    str(asset.get('file_name') or '').strip(),
    str(asset.get('sha256') or '').strip(),
    str(asset.get('download_url') or '').strip(),
]
with open(sys.argv[2], 'w', encoding='utf-8') as out:
    for item in fields:
        out.write(item.replace('\r', '').replace('\n', '') + '\n')
PY
elif command -v jq >/dev/null 2>&1; then
    jq -r '[
        (.latest_version // ""),
        (.asset.file_name // ""),
        (.asset.sha256 // ""),
        (.asset.download_url // "")
    ] | .[]' "$work_dir/check.json" > "$work_dir/meta.txt" || fail '更新服务器返回的数据格式不正确。'
else
    awk '
    function extract(src, key,    pat, s) {
        pat = "\"" key "\"[ \t\r\n]*:[ \t\r\n]*\"[^\"]*\""
        if (match(src, pat)) {
            s = substr(src, RSTART, RLENGTH)
            sub(/^[^:]*:[ \t\r\n]*"/, "", s)
            sub(/"$/, "", s)
            return s
        }
        return ""
    }
    { text = text $0 }
    END {
        ver = extract(text, "latest_version")
        asset = ""
        if (match(text, /"asset"[ \t\r\n]*:[ \t\r\n]*\{/)) {
            asset = substr(text, RSTART)
        }
        print ver
        print extract(asset, "file_name")
        print extract(asset, "sha256")
        print extract(asset, "download_url")
    }' "$work_dir/check.json" > "$work_dir/meta.txt"
fi

{
    IFS= read -r raw_version || raw_version=
    IFS= read -r raw_file_name || raw_file_name=
    IFS= read -r expected || expected=
    IFS= read -r download_url || download_url=
} < "$work_dir/meta.txt"

case "$download_url" in
    https://*) ;;
    *) fail '更新服务器暂未提供当前平台的安装包。' ;;
esac
case "$download_url" in
    *[[:space:]]*) fail '更新下载链接格式无效。' ;;
esac

asset=${raw_file_name##*/}
printf '%s\n' "$asset" | awk '/^[A-Za-z0-9][A-Za-z0-9._+-]*$/ {ok=1} END {exit !ok}' ||
    fail '更新包文件名无效。'

expected=$(printf '%s' "$expected" | tr 'A-F' 'a-f')
printf '%s\n' "$expected" | awk 'length($0)==64 && $0 !~ /[^0-9a-f]/ {ok=1} END {exit !ok}' ||
    fail "更新源缺少 $asset 的有效 SHA256 校验信息。"

printf '正在下载 %s…\n' "$asset"
curl --proto '=https' --proto-redir '=https' -fsSL \
    --connect-timeout 15 --max-time 1800 \
    -o "$work_dir/$asset" "$download_url" || fail '下载失败，请检查网络连接。'

if [ "$hash_tool" = sha256sum ]; then
    actual=$(sha256sum "$work_dir/$asset" | awk '{ print $1 }' | tr 'A-F' 'a-f')
else
    actual=$(shasum -a 256 "$work_dir/$asset" | awk '{ print $1 }' | tr 'A-F' 'a-f')
fi
[ "$actual" = "$expected" ] || fail 'SHA256 校验不通过，请重新下载安装。'

mkdir "$work_dir/unpacked"
case "$asset" in
    *.zip)
        if [ "$system" = Darwin ]; then
            /usr/bin/ditto -x -k "$work_dir/$asset" "$work_dir/unpacked"
        else
            command -v unzip >/dev/null 2>&1 || fail '缺少 unzip。'
            unzip -q "$work_dir/$asset" -d "$work_dir/unpacked"
        fi
        ;;
    *.tar.gz|*.tgz)
        tar -xzf "$work_dir/$asset" -C "$work_dir/unpacked"
        ;;
    *.tar.xz)
        tar -xJf "$work_dir/$asset" -C "$work_dir/unpacked"
        ;;
    *) fail "不支持的安装包格式：$asset。" ;;
esac

binary=
if [ -f "$work_dir/unpacked/bin/pingkk" ] && [ ! -L "$work_dir/unpacked/bin/pingkk" ]; then
    binary="$work_dir/unpacked/bin/pingkk"
elif [ "$system" = Darwin ] &&
    [ -f "$work_dir/unpacked/pingkk.app/Contents/MacOS/pingkk-cli" ] &&
    [ ! -L "$work_dir/unpacked/pingkk.app/Contents/MacOS/pingkk-cli" ]; then
    binary="$work_dir/unpacked/pingkk.app/Contents/MacOS/pingkk-cli"
fi
[ -n "$binary" ] || fail '下载包中缺少 CLI 程序。'
chmod 755 "$binary"
"$binary" --help >/dev/null || fail '程序无法运行，请检查系统版本及运行库是否满足 README 中的兼容性要求。'

if [ -d "$work_dir/unpacked/licenses" ]; then
    install -m 644 "$work_dir/unpacked/licenses/"* "$prefix/share/pingkk/licenses/" ||
        fail '无法安装许可证文件，请检查安装目录权限。'
fi
install -m 755 "$binary" "$prefix/bin/pingkk" || fail '无法安装命令行程序，请检查安装目录权限。'
version=${raw_version#v}
if [ -n "$version" ]; then
    printf '安装完成（v%s）：%s/bin/pingkk\n' "$version" "$prefix"
else
    printf '安装完成：%s/bin/pingkk\n' "$prefix"
fi
case ":${PATH:-}:" in
    *":$prefix/bin:"*) printf '运行 pingkk --help 开始使用。\n' ;;
    *)
        if [ "$prefix" = "${HOME:-}/.local" ]; then
            printf '%s\n' '当前终端执行：export PATH="$HOME/.local/bin:$PATH"'
            printf '%s\n' '也可将这行加入你的 Shell 配置文件，后续打开终端即可使用 pingkk。'
        fi
        printf '请将 %s/bin 加入 PATH，或直接运行 %s/bin/pingkk --help。\n' "$prefix" "$prefix"
        ;;
esac
