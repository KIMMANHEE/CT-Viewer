# Custom vcpkg triplet: same as the built-in x64-windows (dynamic CRT + DLLs)
# but pins the MSVC toolset to v143 (Visual Studio 2022, MSVC 14.4x).
#
# Why: VTK 9.3's vendored fmt (ThirdParty/diy2) uses
# stdext::checked_array_iterator, which the newest MSVC STL (VS2026 / 14.51)
# has REMOVED, so VTK fails to compile there. The v143 toolset still provides
# it, so building the dependencies with v143 gets a clean VTK build.
#
# Usage (see BUILD.md): configure with
#   -DVCPKG_OVERLAY_TRIPLETS=triplets -DVCPKG_TARGET_TRIPLET=x64-windows-v143
# and build the app itself with the matching toolset: -T v143

set(VCPKG_TARGET_ARCHITECTURE x64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE dynamic)

set(VCPKG_PLATFORM_TOOLSET v143)
