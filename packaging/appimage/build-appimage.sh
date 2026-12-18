#!/usr/bin/env bash
# Packs an already compiled AgIsoDDOPGenerator into a single-file AppImage.
#
#   packaging/appimage/build-appimage.sh <build-dir> [output-file]
#
# <build-dir> is a configured and built CMake build directory. The output defaults to
# AgIsoDDOPGenerator-x86_64.AppImage in the current directory.
#
# The AppDir is filled by `cmake --install`, so the AppImage carries the same desktop entry,
# MIME type and icons as a normal install. No libraries are bundled: SDL3 is linked in
# statically, and OpenGL and the C/C++ runtime have to come from the host, as they do for the
# plain binary. Build on the oldest distribution you want to support (CI uses Ubuntu 22.04).
#
# Needs cmake, mksquashfs (squashfs-tools) with zstd support, and curl and sha256sum to fetch the
# AppImage runtime. Set APPIMAGE_RUNTIME to the path of a runtime you already have to skip the
# download; it is checked against the same checksum.

set -euo pipefail

# Pinned AppImage type 2 runtime. It is statically linked, so the AppImage needs no libfuse2 on
# the host, only fusermount (fuse3) or the --appimage-extract-and-run flag.
RUNTIME_URL="https://github.com/AppImage/type2-runtime/releases/download/20251108/runtime-x86_64"
RUNTIME_SHA256="2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d"

if [[ $# -lt 1 || $# -gt 2 ]]; then
  echo "usage: $0 <build-dir> [output-file]" >&2
  exit 2
fi

build_dir="$1"
output="${2:-AgIsoDDOPGenerator-x86_64.AppImage}"

if [[ ! -f "${build_dir}/CMakeCache.txt" ]]; then
  echo "error: ${build_dir} is not a CMake build directory" >&2
  exit 1
fi

work_dir="$(mktemp -d)"
trap 'rm -rf "${work_dir}"' EXIT
app_dir="${work_dir}/AppDir"

# Fetch and verify the runtime.
runtime="${APPIMAGE_RUNTIME:-}"
if [[ -z "${runtime}" ]]; then
  runtime="${work_dir}/runtime-x86_64"
  curl --fail --silent --show-error --location --output "${runtime}" "${RUNTIME_URL}"
fi
echo "${RUNTIME_SHA256}  ${runtime}" | sha256sum --check --quiet -

# Fill the AppDir from the install rules. The AgIsoStack++ submodule installs its static libraries
# and headers too, so only bin and share are carried over.
stage_dir="${work_dir}/stage"
DESTDIR="${stage_dir}" cmake --install "${build_dir}" --prefix /usr --strip >/dev/null
mkdir -p "${app_dir}/usr"
mv "${stage_dir}/usr/bin" "${stage_dir}/usr/share" "${app_dir}/usr/"

# The AppImage spec expects the entry point, desktop entry and icon at the AppDir root.
ln -s usr/bin/AgIsoDDOPGenerator "${app_dir}/AppRun"
ln -s usr/share/applications/agisoddopgenerator.desktop "${app_dir}/agisoddopgenerator.desktop"
ln -s usr/share/icons/hicolor/scalable/apps/agisoddopgenerator.svg \
  "${app_dir}/agisoddopgenerator.svg"
ln -s agisoddopgenerator.svg "${app_dir}/.DirIcon"

for path in AppRun agisoddopgenerator.desktop agisoddopgenerator.svg .DirIcon; do
  if [[ ! -e "${app_dir}/${path}" ]]; then
    echo "error: ${path} in the AppDir points at nothing; did the install rules change?" >&2
    exit 1
  fi
done

# Fixed permissions, whatever the umask of the build.
chmod -R u=rwX,go=rX "${app_dir}"

# An AppImage is the runtime followed by a squashfs image of the AppDir.
mksquashfs "${app_dir}" "${work_dir}/AppDir.squashfs" \
  -root-owned -noappend -no-progress -quiet -comp zstd -Xcompression-level 19
cat "${runtime}" "${work_dir}/AppDir.squashfs" >"${output}"
chmod 755 "${output}"

echo "Wrote ${output}"
