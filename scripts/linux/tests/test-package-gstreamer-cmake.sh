#!/usr/bin/env bash
# The real CPackOptions.cmake on a fake image: what it stages, what stops it, what the launchers unset. No library or package is real.
set -euo pipefail
# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
work=$SUITE_WORK project="$SUITE_WORK/project" image="$SUITE_WORK/image" log="$SUITE_WORK/log"
real_hub="$SUITE_ROOT/third_party/ANTfrastructure" hub="$project/third_party/ANTfrastructure"
packaging=linux/scripts/06-packaging
mkdir -p "$hub/$packaging" "$hub/linux/scripts/01-core" "$work/modules" "$work/bin" "$work/ort" "$work/away" \
  "$image/pluginsdir" "$image/pluginscannerdir" "$image/nss"
cp -R "$SUITE_ROOT/cmake" "$project/cmake"
cp -R "$real_hub/cmake" "$hub/cmake"
cp "$real_hub/linux/scripts/01-core/logging.sh" "$hub/linux/scripts/01-core/"

# Every other script of the hub only records its call, and the first one the tree it finds.
cat > "$work/recorder" <<'RECORDER'
#!/usr/bin/env bash
[ -e "$STAGE.tree" ] || (cd "$STAGE" && find . -type f | sort) > "$STAGE.tree"
printf '%s %s\n' "${0##*/}" "$*" >> "$STAGE.calls"
RECORDER
for script in "$real_hub/$packaging"/*.sh; do cp "$work/recorder" "$hub/$packaging/${script##*/}"; done
cp "$real_hub/$packaging/gstreamer-bundle.sh" "$real_hub/$packaging/glibc-sonames.txt" "$hub/$packaging/"
cat > "$work/bin/ldd" <<'LDD'
#!/usr/bin/env bash
case "$1" in *libgstsrtp.so) echo "libnss3.so => $NSS_DIR/libnss3.so (0x1)" ;; *) echo 'libc.so.6 => /lib/libc.so.6 (0x1)' ;; esac
LDD
chmod +x "$work/bin/ldd"
export NSS_DIR="$image/nss" PATH="$work/bin:$PATH"

# Usage: stub_module NAME; the real module's functions, all of them empty.
stub_module() {
  tr -s '\n ' ' ' < "$SUITE_ROOT/cmake/$1.cmake" | grep -oE '\bfunction\( ?[a-z_]+' \
    | sed -E 's/function\( ?(.*)/function(\1)\nendfunction()/' > "$work/modules/$1.cmake"
}
stub_module ThirdPartyNotices
stub_module OrtPackageVariant
cat >> "$work/modules/OrtPackageVariant.cmake" <<'CMAKE'
macro(accelerantgine_require_gpu_packaging_hub root out)
  set(${out} "${root}/third_party/ANTfrastructure/linux/scripts/06-packaging/ort-runtime-bundle.sh")
endmacro()
CMAKE
echo 'set(Python3_EXECUTABLE true)' > "$work/modules/FindPython3.cmake"
# The hub's real closure function, without the package identity, which would fetch appimagetool.
cat > "$work/modules/CPackCommon.cmake" <<'CMAKE'
include("${CMAKE_SOURCE_DIR}/third_party/ANTfrastructure/cmake/CPackCommon.cmake")
macro(kataglyphis_cpack_common)
endmacro()
CMAKE
cat > "$work/modules/FindPkgConfig.cmake" <<'CMAKE'
macro(pkg_get_variable out package name)
  set(${out} "${IMAGE}/${name}")
endmacro()
CMAKE
cat > "$project/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.24)
project(AccelerANTgine VERSION 1.0 LANGUAGES NONE)
set(CMAKE_MODULE_PATH "${MODULES}" "${CMAKE_SOURCE_DIR}/cmake" "${CMAKE_SOURCE_DIR}/third_party/ANTfrastructure/cmake")
foreach(program IN LISTS PROGRAMS)
  add_executable(AccelerANTgine_${program} IMPORTED)
  set_target_properties(AccelerANTgine_${program} PROPERTIES IMPORTED_LOCATION "/build/AccelerANTgine_${program}")
endforeach()
include("${CMAKE_SOURCE_DIR}/cmake/CPackOptions.cmake")
CMAKE

plugins=$(sed -n '/^  set(_gst_plugins$/,/)$/p' "$project/cmake/CPackOptions.cmake" | grep -oE '^      [a-z0-9]+' | tr -d ' ')
for plugin in $plugins; do echo "$plugin" > "$image/pluginsdir/libgst$plugin.so"; done
echo scanner > "$image/pluginscannerdir/gst-plugin-scanner"
for module in libnss3 libsoftokn3 libfreeblpriv3 libfreebl3; do echo "$module" > "$image/nss/$module.so"; done
touch "$work/ort/libonnxruntime_providers_shared.so" "$work/ort/libonnxruntime_providers_cuda.so"

# Usage: configure CASE VARIANT PROGRAMS
configure() {
  cmake -S "$project" -B "$work/build-$1" -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_INSTALL_LIBDIR=lib "-DMODULES=$work/modules" \
    "-DIMAGE=$image" "-DKATAGLYPHIS_ORT_VARIANT=$2" "-DPROGRAMS=$3" "-D_ONNXRUNTIME_LIB=$work/ort/libonnxruntime.so"
}
# Usage: stage NAME CASE; installs CASE's build into a new folder, which the checks below then read.
stage() {
  export STAGE="$work/stage-$1"
  mkdir "$STAGE"
  DESTDIR="$STAGE" cmake --install "$work/build-$2" --prefix /usr
}
staged() { grep -Fxq "./usr/lib/accelerantgine/$1" "$STAGE.tree"; }
quietly() { "$@" > "$log" 2>&1 || { cat "$log" >&2; exit 1; }; }

quietly configure cpu cpu 'cli;demo'
quietly stage cpu cpu
[[ $(wc -w <<< "$plugins") -ge 25 ]] || fail "only $(wc -w <<< "$plugins") plugins are listed"
for file in $(printf 'gstreamer-1.0/libgst%s.so ' $plugins) libexec/gst-plugin-scanner libsoftokn3.so libfreeblpriv3.so libfreebl3.so; do
  staged "$file" || fail "$file is not staged before the loader and the closure run"
done
if staged gstreamer-1.0/libgstopenh264.so; then fail 'an optional plugin that the image lacks is staged'; fi
[[ $(cat "$STAGE/usr/lib/accelerantgine/gstreamer-1.0/libgstwebrtc.so") == webrtc ]] || fail "the staged plugin is not the image's"
# The camera plugin's folder lies outside this fake image, so the call itself is read.
copy_call=$(grep -F ' copy --dest ' "$work/build-cpu/cmake_install.cmake")
for option in '--optional libcamera' '--plugin-dir /opt/libcamera/lib/gstreamer-1.0'; do
  [[ $copy_call == *" $option "* ]] || fail "the Raspberry Pi's camera plugin stays behind without '$option'"
done

# The Windows programs clear the same names themselves, so their list is the one to compare with.
names=$(grep -oE '"GST_[A-Z0-9_]+"' "$SUITE_ROOT/Src/standalone_gstreamer_environment.hpp" | tr -d '"' | sort)
[[ $(wc -w <<< "$names") -ge 9 ]] || fail 'the Windows list of variables was not found'
launchers() { grep '^bundle-loader.sh .*bin/AccelerANTgine' "$STAGE.calls"; }
unset_names() { launchers | grep -oE -- '--unset-env [A-Z0-9_]+' | cut -d' ' -f2 | sort; }
[[ $(unset_names) == "$names" ]] || fail "the launchers unset '$(unset_names | xargs)', the Windows programs '$(xargs <<< "$names")'"
[[ $(launchers) == *' bin/AccelerANTgine_cli bin/AccelerANTgine_demo' ]] || fail "both programs need such a launcher: $(launchers)"

echo openh264 > "$image/pluginsdir/libgstopenh264.so"
quietly stage optional cpu
staged gstreamer-1.0/libgstopenh264.so || fail 'an optional plugin of the image is not staged'
quietly configure no-demo cpu cli
quietly stage no-demo no-demo
[[ $(launchers) == *' bin/AccelerANTgine_cli' ]] || fail "a build without the demo: $(launchers)"

# A GPU package takes glibc from its own loader and leaves the GL names to the host.
quietly configure gpu nvidia 'cli;demo'
quietly stage gpu gpu
closure=$(grep -- '--no-default-system' "$STAGE.calls")
while IFS= read -r soname; do
  [[ "$closure " == *" --system $soname "* ]] || fail "the GPU closure would copy glibc's $soname"
done < <(grep '^[^#]' "$hub/$packaging/glibc-sonames.txt" | tr -d '\r')
[[ "$closure " == *' --system libGL.so.1 '* ]] || fail "the GPU closure would copy the host's libGL"
[[ $(grep -c '^bundle-loader.sh .*--external-library-path' "$STAGE.calls") == 2 ]] || fail 'the scanner and the programs need the GPU library path'

mv "$image/nss/libfreebl3.so" "$work/away/"
suite_refuses_logged 'a package without an NSS module was accepted' 'libfreebl3.so is not beside' "$log" stage no-nss cpu
mv "$image/pluginsdir/libgstwebrtc.so" "$work/away/"
suite_refuses_logged 'an image without a plugin was accepted' 'GStreamer plugin webrtc is not in' "$log" configure no-plugin cpu cli
mv "$work/away/libgstwebrtc.so" "$image/pluginsdir/"
mv "$image/pluginscannerdir/gst-plugin-scanner" "$work/away/"
suite_refuses_logged 'an image without a scanner was accepted' 'gst-plugin-scanner is not in' "$log" configure no-scanner cpu cli
suite_finish 'package GStreamer'
echo 'CPackOptions.cmake stages GStreamer, stops on a gap and clears the host settings'
