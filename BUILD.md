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

```bat
git clone https://github.com/microsoft/vcpkg
.\vcpkg\bootstrap-vcpkg.bat
setx VCPKG_ROOT "C:\path\to\vcpkg"
```

의존성은 `vcpkg.json` 매니페스트로 고정되어 있어 **별도 설치 명령이 필요 없습니다**
(CMake 구성 시 자동 설치). 다만 VTK는 최초 빌드가 오래 걸립니다(수십 분~1시간+).
미리 받아두려면:

```bat
vcpkg install --triplet x64-windows
```

## 2. 구성 & 빌드

리포지토리 루트에서:

```bat
cmake --preset vs2022
cmake --build build --config Debug
```

또는 Visual Studio에서 **폴더 열기(Open Folder)** 로 루트를 열면 `CMakePresets.json`을
자동 인식합니다. 산출물: `build\Debug\CTViewer.exe`.

> `POST_BUILD` 단계가 DCMTK/VTK DLL을 exe 옆으로 복사합니다(오프라인 번들 준비, N1).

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
- `vtkGUISupportMFC` 관련 에러 → 사용 안 함(HWND 임베드 방식). 나오면 알려주세요
- MFC ↔ VTK 헤더 매크로 충돌(min/max, GetClassName) → `VtkRenderView.cpp` 상단에서 처리 중
- DLL 누락으로 실행 실패 → 어떤 DLL인지 알려주면 번들 목록에 추가
