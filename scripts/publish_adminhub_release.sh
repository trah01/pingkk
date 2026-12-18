#!/usr/bin/env bash
# CI: publish tagged release assets to AdminHub via /admin/api/v1/ci/releases*.
# Usage:
#   ADMINHUB_ADMIN_URL=https://admin.example.com \
#   ADMINHUB_RELEASE_TOKEN=ahub_tok_... \
#   scripts/publish_adminhub_release.sh <tag> <files-dir> [release-notes-file]
set -euo pipefail

tag=${1:-}
files_dir=${2:-}
notes_file=${3:-}

if [[ -z "${tag}" || -z "${files_dir}" ]]; then
    echo "用法: $0 <tag> <files-dir> [release-notes-file]" >&2
    exit 1
fi
if [[ ! "${tag}" =~ ^v[0-9] ]]; then
    echo "跳过发布：当前引用不是 v* 版本标签（${tag}）。"
    exit 0
fi
if [[ ! -d "${files_dir}" ]]; then
    echo "发布目录不存在：${files_dir}" >&2
    exit 1
fi

admin_url=$(printf '%s' "${ADMINHUB_ADMIN_URL:-}" | tr -d '[:space:]')
admin_url=${admin_url%/}
token=$(printf '%s' "${ADMINHUB_RELEASE_TOKEN:-}" | tr -d '[:space:]')
if [[ -z "${admin_url}" || -z "${token}" ]]; then
    echo "::warning::未配置 ADMINHUB_ADMIN_URL 或 ADMINHUB_RELEASE_TOKEN，跳过发布到 AdminHub。"
    exit 0
fi

# Mask private AdminHub URL/host in public GitHub Actions logs.
echo "::add-mask::${admin_url}"
admin_host=${admin_url#https://}
admin_host=${admin_host#http://}
admin_host=${admin_host%%/*}
if [[ -n "${admin_host}" ]]; then
    echo "::add-mask::${admin_host}"
fi
if [[ ! "${admin_url}" =~ ^https:// ]]; then
    echo "ADMINHUB_ADMIN_URL 必须使用 https:// 地址。" >&2
    exit 1
fi

app_key=${ADMINHUB_APP_KEY:-pingkk}
version=${tag#v}
channel=${ADMINHUB_CHANNEL:-}
if [[ -z "${channel}" ]]; then
    version_lower=$(printf '%s' "${version}" | tr '[:upper:]' '[:lower:]')
    case "${version_lower}" in
        *alpha*) channel="alpha" ;;
        *beta*|*rc*) channel="beta" ;;
        *) channel="stable" ;;
    esac
fi
storage_profile_id=$(printf '%s' "${ADMINHUB_STORAGE_PROFILE_ID:-}" | tr -d '[:space:]')

release_notes=""
if [[ -n "${notes_file}" && -r "${notes_file}" ]]; then
    release_notes=$(cat "${notes_file}")
fi

work_dir=$(mktemp -d)
trap 'rm -rf "${work_dir}"' EXIT

request() {
    curl --proto '=https' -sS --retry 3 --connect-timeout 20 \
        -H "Authorization: Bearer ${token}" "$@"
}

# 1. Create or idempotently fetch the draft/existing release.
jq -n \
    --arg app_key "${app_key}" \
    --arg channel "${channel}" \
    --arg version "${version}" \
    --arg release_notes "${release_notes}" \
    '{
        app_key: $app_key,
        channel: $channel,
        version: $version,
        release_notes: $release_notes,
        publish_now: false,
        ensure: true
    }' > "${work_dir}/create_release.json"

status=$(request -X POST \
    -H "Content-Type: application/json" \
    --data @"${work_dir}/create_release.json" \
    -o "${work_dir}/release.json" \
    -w '%{http_code}' \
    "${admin_url}/admin/api/v1/ci/releases")
if [[ "${status}" != "200" && "${status}" != "201" ]]; then
    err_msg=$(jq -r '.message // .error // empty' "${work_dir}/release.json" 2>/dev/null || true)
    echo "创建 AdminHub 版本失败：HTTP ${status}${err_msg:+ (${err_msg})}" >&2
    exit 1
fi

release_id=$(jq -r '.id // empty' "${work_dir}/release.json")
if [[ -z "${release_id}" ]]; then
    echo "AdminHub 未返回有效的 release_id。" >&2
    exit 1
fi
jq -r '.assets[]?.file_name // empty' "${work_dir}/release.json" > "${work_dir}/existing_assets.txt"

classify_asset() {
    local name=$1
    local platform="" arch="" pkg=""
    case "${name}" in
        SHA256SUMS.txt|*.sha256|*.sig) return 1 ;;
        *windows*x64*|*windows*amd64*) platform="windows"; arch="amd64" ;;
        *windows*arm64*) platform="windows"; arch="arm64" ;;
        *macos*arm64*) platform="macos"; arch="arm64" ;;
        *macos*intel*|*macos*x86_64*|*macos*amd64*) platform="macos"; arch="amd64" ;;
        *macos*universal*) platform="macos"; arch="universal" ;;
        *linux*x64*|*linux*amd64*) platform="linux"; arch="amd64" ;;
        *linux*arm64*) platform="linux"; arch="arm64" ;;
        *linux*x86*|*linux*i386*) platform="linux"; arch="x86" ;;
        *.apk)
            platform="android"
            case "${name}" in
                *arm64*) arch="arm64-v8a" ;;
                *armeabi*|*armv7*) arch="armeabi-v7a" ;;
                *x86_64*|*amd64*) arch="amd64" ;;
                *x86*) arch="x86" ;;
                *) arch="universal" ;;
            esac
            ;;
        *) return 1 ;;
    esac

    case "${name}" in
        *-macos-*-cli.zip) pkg="other" ;;
        *.tar.gz|*.tgz) pkg="tar.gz" ;;
        *.tar.xz) pkg="tar.xz" ;;
        *.deb) pkg="deb" ;;
        *.zip) pkg="zip" ;;
        *.exe) pkg="exe" ;;
        *.msi) pkg="msi" ;;
        *.dmg) pkg="dmg" ;;
        *.pkg) pkg="pkg" ;;
        *.apk) pkg="apk" ;;
        *.ipa) pkg="ipa" ;;
        *) pkg="other" ;;
    esac
    printf '%s %s %s\n' "${platform}" "${arch}" "${pkg}"
}

# Upload primary GUI update packages first so AdminHub PickAsset returns the GUI
# package on /v1/updates/check for each (platform, arch), then upload remaining files.
priority_order=(
    "pingkk-windows-x64-portable.exe"
    "pingkk-windows-arm64-portable.exe"
    "pingkk-macos-arm64-gui.zip"
    "pingkk-macos-intel-gui.zip"
    "pingkk-linux-x64-portable.tar.xz"
    "pingkk-linux-arm64-portable.tar.xz"
    "pingkk-linux-x86-portable.tar.xz"
)

: > "${work_dir}/ordered_files.txt"
: > "${work_dir}/seen_files.txt"
for pname in "${priority_order[@]}"; do
    if [[ -f "${files_dir}/${pname}" ]]; then
        printf '%s\n' "${files_dir}/${pname}" >> "${work_dir}/ordered_files.txt"
        printf '%s\n' "${pname}" >> "${work_dir}/seen_files.txt"
    fi
done
while IFS= read -r file; do
    name=$(basename "${file}")
    if ! grep -Fxq "${name}" "${work_dir}/seen_files.txt"; then
        printf '%s\n' "${file}" >> "${work_dir}/ordered_files.txt"
        printf '%s\n' "${name}" >> "${work_dir}/seen_files.txt"
    fi
done < <(find "${files_dir}" -maxdepth 1 -type f | sort)

uploaded=0
skipped_existing=0
skipped_linux=0
linux_unsupported=0

while IFS= read -r file; do
    [[ -n "${file}" ]] || continue
    name=$(basename "${file}")
    if ! meta=$(classify_asset "${name}"); then
        echo "跳过非安装包文件：${name}"
        continue
    fi
    read -r platform arch pkg <<< "${meta}"

    if grep -Fxq "${name}" "${work_dir}/existing_assets.txt"; then
        echo "产物已存在，跳过：${name}"
        skipped_existing=$((skipped_existing + 1))
        continue
    fi
    if [[ "${platform}" == "linux" && "${linux_unsupported}" -eq 1 ]]; then
        skipped_linux=$((skipped_linux + 1))
        continue
    fi

    form_args=(
        -F "platform=${platform}"
        -F "arch=${arch}"
        -F "package_type=${pkg}"
        -F "file=@${file}"
    )
    if [[ -n "${storage_profile_id}" ]]; then
        form_args+=(-F "storage_profile_id=${storage_profile_id}")
    fi

    echo "上传到 AdminHub：${name} (${platform}/${arch})"
    status=$(request -X POST --max-time 1800 \
        "${form_args[@]}" \
        -o "${work_dir}/upload.json" \
        -w '%{http_code}' \
        "${admin_url}/admin/api/v1/ci/releases/${release_id}/assets/upload")

    if [[ "${status}" == "201" || "${status}" == "200" ]]; then
        uploaded=$((uploaded + 1))
        continue
    fi

    err_msg=$(jq -r '.message // .error // empty' "${work_dir}/upload.json" 2>/dev/null || true)
    err_lower=$(printf '%s' "${err_msg}" | tr '[:upper:]' '[:lower:]')
    if [[ "${platform}" == "linux" && "${status}" == "400" && "${err_lower}" == *"invalid platform"* ]]; then
        echo "::warning::AdminHub 服务端当前尚未支持 linux 平台，已跳过 Linux 产物（升级 AdminHub 支持 linux 后将自动生效）。"
        linux_unsupported=1
        skipped_linux=$((skipped_linux + 1))
        continue
    fi

    echo "上传产物 ${name} 失败：HTTP ${status}${err_msg:+ (${err_msg})}" >&2
    exit 1
done < "${work_dir}/ordered_files.txt"

if [[ $((uploaded + skipped_existing)) -eq 0 ]]; then
    echo "没有任何产物成功上传到 AdminHub，终止发布。" >&2
    exit 1
fi

# 2. Publish the release.
status=$(request -X POST \
    -o "${work_dir}/publish.json" \
    -w '%{http_code}' \
    "${admin_url}/admin/api/v1/ci/releases/${release_id}/publish")
if [[ "${status}" != "200" ]]; then
    err_msg=$(jq -r '.message // .error // empty' "${work_dir}/publish.json" 2>/dev/null || true)
    echo "发布 AdminHub 版本失败：HTTP ${status}${err_msg:+ (${err_msg})}" >&2
    exit 1
fi

echo "已发布 ${app_key} ${version} (${channel}) 到 AdminHub：新上传 ${uploaded} 个，复用已有 ${skipped_existing} 个，跳过 Linux ${skipped_linux} 个。"
