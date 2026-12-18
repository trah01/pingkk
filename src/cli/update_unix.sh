#!/bin/sh
# Embedded in the CLI; checks AdminHub (update.trah.cn) and installs SHA256-verified packages.
set -eu

target=$1
current_version=$2
language=$3
mode=${4:-update}
staged=
work_dir=
say() {
    if [ "${language}" = en ]; then printf '%s\n' "$2"; else printf '%s\n' "$1"; fi
}
fail() { say "$1" "$2" >&2; exit 1; }
cleanup() {
    [ -z "${staged}" ] || as_target_user rm -f "${staged}" >/dev/null 2>&1 || true
    [ -z "${work_dir}" ] || rm -rf "${work_dir}"
}
trap 'update_status=$?; cleanup; exit "${update_status}"' EXIT
trap 'exit 1' HUP INT TERM

for tool in curl uname mktemp awk sed tr mkdir chmod mv install; do
    command -v "${tool}" >/dev/null 2>&1 || fail "缺少工具：${tool}。" "Required tool not found: ${tool}."
done
case "${target}" in
    /*.app/Contents/MacOS/*)
        [ "${mode}" = gui ] || fail '请下载图形界面包更新应用包中的程序。' 'Download the GUI package to update a program inside an app bundle.' ;;
    /*) ;;
    *) fail '无法确定当前程序的绝对路径。' 'Unable to determine the absolute path of the current program.' ;;
esac
[ -f "${target}" ] && [ ! -L "${target}" ] || fail '当前程序不存在或路径已变化。' 'The current program is missing or its path has changed.'

system=$(uname -s)
machine=$(uname -m)
case "${system}" in
    Darwin)
        if [ "$(sysctl -n hw.optional.arm64 2>/dev/null || true)" = 1 ]; then machine=arm64; fi
        platform=macos
        case "${machine}" in
            arm64|aarch64) arch=arm64 ;;
            x86_64|amd64) arch=amd64 ;;
            *) fail "不支持的架构：${machine}。" "Unsupported architecture: ${machine}." ;;
        esac
        if [ "${mode}" = gui ]; then
            package_type=zip
        else
            # Prefer standalone CLI zip (uploaded as package_type=other); AdminHub
            # falls back to the primary macOS GUI zip (which also bundles pingkk-cli).
            package_type=other
        fi
        [ -x /usr/bin/ditto ] || fail '缺少 ditto。' '/usr/bin/ditto is required.'
        ;;
    Linux)
        platform=linux
        case "${machine}" in
            x86_64|amd64) arch=amd64 ;;
            aarch64|arm64) arch=arm64 ;;
            i386|i486|i586|i686) arch=x86 ;;
            *) fail "不支持的架构：${machine}。" "Unsupported architecture: ${machine}." ;;
        esac
        if command -v ldd >/dev/null 2>&1 && ldd --version 2>&1 | awk '/musl/ { found=1 } END { exit !found }'; then
            fail '发布包需要 glibc 2.28 及以上，不支持 musl。' 'Release packages require glibc 2.28 or later and do not support musl.'
        fi
        if [ "${mode}" = gui ]; then
            if command -v dpkg-deb >/dev/null 2>&1; then package_type=deb
            else package_type=tar.xz
            fi
        else
            package_type=tar.gz
            command -v tar >/dev/null 2>&1 || fail '缺少 tar。' 'tar is required.'
        fi
        ;;
    *) fail "不支持的系统：${system}。" "Unsupported system: ${system}." ;;
esac

if command -v sha256sum >/dev/null 2>&1; then hash_tool=sha256sum
elif command -v shasum >/dev/null 2>&1; then hash_tool=shasum
else fail '缺少 SHA256 校验工具。' 'A SHA256 checksum tool is required.'
fi

# The launcher has already selected a writable installation or user directory.
work_dir=$(mktemp -d "${0}.work.XXXXXXXX") ||
    fail '无法创建更新目录，请检查程序目录或用户目录的写入权限。' 'Unable to create the update directory. Check write permissions for the program or user directory.'

update_base='https://update.trah.cn'
app_key='pingkk'
update_channel='stable'
check_url="${update_base}/v1/updates/check?app_key=${app_key}&platform=${platform}&arch=${arch}&channel=${update_channel}&package_type=${package_type}&current_version=${current_version}"

if [ "${mode}" = gui ]; then
    say '正在检查图形界面更新（update.trah.cn）……' 'Checking for GUI updates (update.trah.cn)...'
else
    say '正在检查更新（update.trah.cn）……' 'Checking for updates (update.trah.cn)...'
fi

curl --proto '=https' --proto-redir '=https' -fsSL \
    --connect-timeout 10 --max-time 15 \
    -o "${work_dir}/check.json" "${check_url}" ||
    fail '无法连接更新服务器（update.trah.cn），当前程序未改动。' 'Unable to reach the update server (update.trah.cn). The current program was not changed.'

if command -v python3 >/dev/null 2>&1; then
    python3 - "${work_dir}/check.json" "${work_dir}/meta.txt" <<'PY' || \
        fail '更新服务器返回的数据格式不正确，当前程序未改动。' 'Invalid response from the update server. The current program was not changed.'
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
    ] | .[]' "${work_dir}/check.json" > "${work_dir}/meta.txt" || \
        fail '更新服务器返回的数据格式不正确，当前程序未改动。' 'Invalid response from the update server. The current program was not changed.'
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
    }' "${work_dir}/check.json" > "${work_dir}/meta.txt"
fi

{
    IFS= read -r raw_version || raw_version=
    IFS= read -r raw_file_name || raw_file_name=
    IFS= read -r expected || expected=
    IFS= read -r download_url || download_url=
} < "${work_dir}/meta.txt"

tag=${raw_version#v}
printf '%s\n' "${tag}" | awk '/^[0-9]+\.[0-9]+\.[0-9]+$/ {ok=1} END {exit !ok}' ||
    fail '更新服务器未返回有效的版本号，当前程序未改动。' 'The update server did not return a valid version. The current program was not changed.'

version_is_newer() {
    awk -v old="${current_version}" -v new="$1" 'BEGIN {
        split(old,a,"."); split(new,b,".");
        for(i=1;i<=3;i++) {if(b[i]+0>a[i]+0)exit 0; if(b[i]+0<a[i]+0)exit 1} exit 1
    }'
}
no_update_needed() {
    if [ "${current_version}" = "$1" ]; then
        say "当前版本 ${current_version} 已是最新。" "Current version ${current_version} is up to date."
    else
        say "更新源版本 $1 较旧，保留当前版本 ${current_version}。" "The source version $1 is older; keeping current version ${current_version}."
    fi
}

if [ "${mode}" != gui ] && ! version_is_newer "${tag}"; then
    no_update_needed "${tag}"
    exit 0
fi

case "${download_url}" in
    https://*) ;;
    *) fail '当前平台暂无可用安装包，当前程序未改动。' 'No downloadable package is available for this platform. The current program was not changed.' ;;
esac
case "${download_url}" in
    *[[:space:]]*) fail '更新下载链接格式无效，当前程序未改动。' 'Invalid download URL returned by the update server.' ;;
esac

asset=${raw_file_name##*/}
printf '%s\n' "${asset}" | awk '/^[A-Za-z0-9][A-Za-z0-9._+-]*$/ {ok=1} END {exit !ok}' ||
    fail '更新包文件名无效，当前程序未改动。' 'Invalid package file name returned by the update server.'

expected=$(printf '%s' "${expected}" | tr 'A-F' 'a-f')
printf '%s\n' "${expected}" | awk 'length($0)==64 && $0 !~ /[^0-9a-f]/ {ok=1} END {exit !ok}' ||
    fail '更新源缺少有效的 SHA256 校验信息。' 'The update server did not provide a valid SHA256 checksum.'

say "正在下载 ${asset}……" "Downloading ${asset}..."
curl --proto '=https' --proto-redir '=https' -fsSL \
    --connect-timeout 15 --max-time 1800 \
    -o "${work_dir}/${asset}" "${download_url}" ||
    fail '更新下载失败，当前程序未改动。' 'Download failed. The current program was not changed.'

if [ "${hash_tool}" = sha256sum ]; then actual=$(sha256sum "${work_dir}/${asset}" | awk '{print $1}' | tr 'A-F' 'a-f')
else actual=$(shasum -a 256 "${work_dir}/${asset}" | awk '{print $1}' | tr 'A-F' 'a-f')
fi
[ "${actual}" = "${expected}" ] || fail 'SHA256 校验失败，当前程序未改动。' 'SHA256 verification failed. The current program was not changed.'

if [ "${mode}" = gui ]; then
    # 保留已校验的安装文件，供图形安装器异步读取，不替换当前 CLI。
    downloads=${HOME:-}/Downloads
    if [ "${system}" = Linux ] && command -v xdg-user-dir >/dev/null 2>&1; then
        configured_downloads=$(xdg-user-dir DOWNLOAD 2>/dev/null || true)
        [ -z "${configured_downloads}" ] || downloads=${configured_downloads}
    fi
    case "${downloads}" in
        /*) ;;
        *) fail '无法确定下载目录。' 'Unable to determine the Downloads directory.' ;;
    esac
    mkdir -p "${downloads}"
    destination=$(mktemp -d "${downloads}/pingkk-install.XXXXXXXX")
    package="${destination}/${asset}"
    mv "${work_dir}/${asset}" "${package}"
    say "安装包已下载并通过 SHA256 校验：${package}" "Package downloaded and SHA256 verified: ${package}"
    if [ "${system}" = Darwin ]; then
        /usr/bin/ditto -x -k "${package}" "${destination}" || fail '解压应用失败。' 'Unable to extract the application.'
        [ -d "${destination}/pingkk.app" ] && [ ! -L "${destination}/pingkk.app" ] ||
            fail '发布包中缺少 pingkk.app。' 'The release package does not contain pingkk.app.'
        ln -s /Applications "${destination}/Applications"
        say '请将 pingkk.app 拖入 Applications 文件夹完成安装。' 'Drag pingkk.app into Applications to install.'
        /usr/bin/open "${destination}" || fail '无法打开下载目录，请手动打开上述路径。' 'Unable to open the download folder. Open the path above manually.'
    else
        case "${asset}" in
            *.deb) say '请在打开的安装器中确认安装。' 'Confirm installation in the package installer.' ;;
            *) say '当前系统提供便携包，请解压后运行 run-pingkk.sh。' 'A portable package is available for this system. Extract it and run run-pingkk.sh.' ;;
        esac
        command -v xdg-open >/dev/null 2>&1 && xdg-open "${package}" ||
            fail '无法打开安装包，请在桌面环境中手动打开上述路径。' 'Unable to open the package. Open the path above in a desktop session.'
    fi
    exit 0
fi

mkdir "${work_dir}/unpacked"
case "${asset}" in
    *.zip)
        if [ "${system}" = Darwin ]; then
            /usr/bin/ditto -x -k "${work_dir}/${asset}" "${work_dir}/unpacked"
        else
            command -v unzip >/dev/null 2>&1 || fail '缺少 unzip。' 'unzip is required.'
            unzip -q "${work_dir}/${asset}" -d "${work_dir}/unpacked"
        fi
        ;;
    *.tar.gz|*.tgz)
        tar -xzf "${work_dir}/${asset}" -C "${work_dir}/unpacked"
        ;;
    *.tar.xz)
        tar -xJf "${work_dir}/${asset}" -C "${work_dir}/unpacked"
        ;;
    *)
        fail "不支持的更新包格式：${asset}。" "Unsupported update archive format: ${asset}."
        ;;
esac

binary=
if [ -d "${work_dir}/unpacked/bin" ] && [ ! -L "${work_dir}/unpacked/bin" ] &&
    [ -f "${work_dir}/unpacked/bin/pingkk" ] && [ ! -L "${work_dir}/unpacked/bin/pingkk" ]; then
    binary="${work_dir}/unpacked/bin/pingkk"
elif [ "${system}" = Darwin ] &&
    [ -d "${work_dir}/unpacked/pingkk.app/Contents/MacOS" ] &&
    [ ! -L "${work_dir}/unpacked/pingkk.app" ] &&
    [ -f "${work_dir}/unpacked/pingkk.app/Contents/MacOS/pingkk-cli" ] &&
    [ ! -L "${work_dir}/unpacked/pingkk.app/Contents/MacOS/pingkk-cli" ]; then
    binary="${work_dir}/unpacked/pingkk.app/Contents/MacOS/pingkk-cli"
fi
[ -n "${binary}" ] || fail '发布包中缺少命令行程序。' 'The release package does not contain the CLI executable.'

chmod 755 "${binary}"
new_version=$("${binary}" --version 2>/dev/null | sed -n '1s/^v\{0,1\}\([0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*\).*/\1/p') || new_version=
if [ -z "${new_version}" ]; then
    "${binary}" --help > "${work_dir}/help.txt" || fail '新版本无法在当前系统运行，当前程序未改动。' 'The new version cannot run on this system. The current program was not changed.'
    new_version=$(sed -n '1s/.*v\([0-9][0-9]*\.[0-9][0-9]*\.[0-9][0-9]*\).*/\1/p' "${work_dir}/help.txt")
fi
[ -n "${new_version}" ] || fail '无法确认新程序的版本。' 'Unable to determine the new program version.'
if [ "${tag}" != "${new_version}" ]; then
    fail '程序版本与更新来源的版本信息不一致，当前程序未改动。' 'The executable version does not match the update source. The current program was not changed.'
fi
if ! version_is_newer "${new_version}"; then
    no_update_needed "${new_version}"
    exit 0
fi

target_dir=${target%/*}
as_target_user() {
    if [ -w "${target_dir}" ]; then "$@"
    else
        command -v sudo >/dev/null 2>&1 || fail '更新此目录需要管理员权限。' 'Administrator privileges are required to update this directory.'
        sudo "$@"
    fi
}
say "正在更新 ${current_version} → ${new_version}……" "Updating ${current_version} to ${new_version}..."
# Stage on the same filesystem; rename also works while the old Unix binary runs.
staged=$(as_target_user mktemp "${target_dir}/.pingkk-update.XXXXXXXX")
as_target_user install -m 755 "${binary}" "${staged}" || fail '无法准备更新文件，当前程序未改动。' 'Unable to prepare the replacement. The current program was not changed.'
as_target_user mv -f "${staged}" "${target}" || fail '无法替换程序，当前程序未改动。' 'Unable to replace the program. The current program was not changed.'
staged=
say "更新完成：${new_version}" "Updated to ${new_version}."
