# 빌드 가이드 — CT DICOM Viewer (M0 골격)

> 기획서 §8(빌드·의존성·배포) 기준. 이 단계(M0)의 목표는 **"vcpkg로 DCMTK+VTK를
> 빌드하고, MFC 4분할 창에 VTK 뷰포트가 뜨는 것"** 까지입니다.

## 0. 요구 환경 (Windows 전용)

- Windows 10 이상 (요구사항 N2)
- Visual Studio 2022 (C++ 데스크톱 개발 + **MFC** 워크로드 설치 필수)
- CMake 3.21+ (VS에 포함됨)
- Git + [vcpkg](https://vcpkg.io)

> ⚠️ 이 프로젝트는 **Windows에서만 빌드**됩니다. MFC/VTK/DCMTK는 Windows 스택이라
> 리눅스/맥에서는 CMake가 즉시 중단(FATAL_ERROR)됩니다.

## 1. vcpkg 준비

**옵션 A (권장) — Visual Studio 내장 vcpkg 사용**: VS 2022/2026의 "Developer PowerShell"을
열면 `VCPKG_ROOT`가 VS에 내장된 vcpkg로 자동 설정됩니다. 별도 설치가 필요 없습니다.
(내장 vcpkg 경로 예: `...\Microsoft Visual Studio\18\Community\VC\vcpkg`)

**옵션 B — vcpkg를 직접 설치** (프로젝트와 별개의 독립 폴더에):

```bat
cd C:\dev
git clone https://github.com/microsoft/vcpkg
.\vcpkg\bootstrap-vcpkg.bat
setx VCPKG_ROOT "C:\dev\vcpkg"
```

> `setx` 후에는 터미널/VS를 **다시 열어야** 적용됩니다. `C:\dev\vcpkg`와 프로젝트
> `C:\dev\CT-Viewer`는 **나란히**(형제) 두세요 — vcpkg를 프로젝트 안에 넣지 않습니다.

의존성은 `vcpkg.json` 매니페스트로 고정되어 있어 **별도 install 명령이 필요 없습니다**
(CMake 구성 시 자동 설치). VTK는 최초 빌드가 오래 걸립니다(수십 분~1시간+).

## 2. 구성 & 빌드

> ⚠️ **일반 PowerShell/CMD가 아니라 "Developer PowerShell for VS 20xx"** 에서 실행하세요.
> 그래야 `cmake`/`MSBuild`가 PATH에 잡힙니다. 확인: `cmake --version`.

리포지토리 루트(`C:\dev\CT-Viewer`)에서:

```powershell
cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake"
cmake --build build --config Debug
```

- `-G`(제너레이터)를 **생략**했으므로 CMake가 **설치된 최신 Visual Studio를 자동 선택**합니다
  (VS2026도 OK). `CMakePresets.json`의 `vs2022` 프리셋은 VS2022가 설치된 경우에만 쓰세요.
- 첫 번째 명령에서 vcpkg가 DCMTK/VTK를 자동 설치·빌드합니다.

산출물: `build\Debug\CTViewer.exe`.

> `POST_BUILD` 단계가 DCMTK/VTK DLL을 exe 옆으로 복사합니다(오프라인 번들 준비, N1).

### 2.1 ⚠️ VS2026(MSVC 14.5x)에서 VTK가 안 빌드되면 — v143 툴셋 사용

VS2026의 최신 STL은 `stdext::checked_array_iterator`를 **삭제**했는데, VTK 9.3의 내장 fmt가
이를 사용해 **Debug 빌드에서 컴파일 에러**가 납니다(`error C2653: 'stdext' ...`). 검증된
**v143(VS2022) 툴셋**으로 빌드하면 해결됩니다. 리포지토리에 v143 트리플릿
(`triplets/x64-windows-v143.cmake`)이 포함되어 있습니다.

**준비**: VS Installer → VS 수정 → 개별 구성 요소 → **"MSVC v143 - VS 2022 C++ x64/x86 빌드
도구(최신)"** 설치. (목록에 없으면 VS2022 Build Tools를 별도 설치)

**빌드** (build 폴더를 지우고 새로 구성):
```powershell
Remove-Item -Recurse -Force C:\dev\CT-Viewer\build -ErrorAction SilentlyContinue
cmake -B build -S . `
  -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" `
  -DVCPKG_OVERLAY_TRIPLETS=triplets `
  -DVCPKG_TARGET_TRIPLET=x64-windows-v143
cmake --build build --config Debug
```

- `-DVCPKG_OVERLAY_TRIPLETS=triplets -DVCPKG_TARGET_TRIPLET=x64-windows-v143` : **vcpkg가
  DCMTK/VTK를 v143으로 빌드**(VTK의 `stdext` 문제 회피). 트리플릿이 바뀌므로 의존성이 v143으로
  1회 다시 빌드됩니다(시간 소요).
- ⚠️ **`-T v143`은 앱 구성에 붙이지 마세요.** VS2026 제너레이터는 v143 플랫폼 툴셋을 구동하지
  못합니다(`error MSB8020`). 앱은 **VS2026 기본 툴셋으로 빌드**하고, v143으로 만들어진
  라이브러리에 링크합니다 — MSVC v143↔v145는 바이너리 호환이고 앱 코드는 VTK의 문제 헤더
  (diy2/fmt)를 포함하지 않으므로 안전합니다.

## 3. M0 완료 기준 (DoD)

- [ ] vcpkg가 DCMTK, VTK를 성공적으로 빌드
- [ ] `CTViewer.exe` 실행 시 다크 테마 메인 창이 뜬다
- [ ] 좌측 "Patient / Series" 도킹 패널 + 하단 상태바 표시
- [ ] 중앙 **2×2 뷰포트**에 VTK가 렌더된다(현재는 각 패널에 합성 그라디언트 슬라이스 +
      코너 라벨 Axial/Sagittal/Coronal/3D — 실제 DICOM은 M1에서 로딩)
- [ ] View 메뉴에서 3분할 ↔ 4분할 토글 동작

## 4. 아직 아닌 것 (다음 마일스톤)

| 기능 | 마일스톤 |
|------|----------|
| DCMTK 시리즈 로딩 → HU 볼륨 적층 → 실제 3방향 MPR | M1 |
| 툴바(아이콘), 휠 스크롤 / WL·WW 드래그 / Zoom·Pan / HUD | M2 |
| 거리(mm)·HU 측정, 오버레이/초기화 | M3 |
| Setup.exe 패키징, 클린 Win10 검증 | M4 |

## 5. 빌드가 막힐 때 (에이전트에게 피드백할 것)

이 세션(리눅스)에서는 컴파일을 검증할 수 없습니다. VS에서 나온 **컴파일/링크 에러
로그 전체**와, 실행됐다면 **창 스크린샷**을 붙여 주세요. 특히:

- `find_package(VTK ...)` 컴포넌트 이름 불일치 → 설치된 VTK 버전에 맞춰 조정
- **VTK 자체 컴파일 실패** → `vcpkg.json`에서 vtk는 `default-features: false`(core만)로
  받습니다. 우리가 링크하는 렌더/이미징/인터랙션 모듈은 전부 core에 포함됩니다. 그래도
  최신 MSVC(예: VS2026 14.51)에서 core VTK가 깨지면, VS Installer로 **v143(VS2022) 빌드
  도구**를 설치하고 커스텀 트리플릿(`set(VCPKG_PLATFORM_TOOLSET v143)`)으로 빌드하세요.
  실제 에러는 `build\vcpkg_installed\vcpkg\blds\vtk\install-x64-windows-dbg-out.log` 참고.
- `vtkGUISupportMFC` 관련 에러 → 사용 안 함(HWND 임베드 방식). 나오면 알려주세요
- MFC ↔ VTK 헤더 매크로 충돌(min/max, GetClassName) → `VtkRenderView.cpp` 상단에서 처리 중
- DLL 누락으로 실행 실패 → 어떤 DLL인지 알려주면 번들 목록에 추가
