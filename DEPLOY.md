# 배포 가이드 — 오프라인 독립 실행형 / Setup.exe (M4)

> 목표(N1·N3): 인터넷 없는 **깨끗한 Windows 10**에서 완결 구동되는 스탠드얼론 산출물.
> 두 가지 형태를 만든다 — ① 포터블 zip(폴더+exe), ② `Setup.exe`(Inno Setup).

## 0. 왜 Release인가 (중요)

**반드시 Release로 패키징한다.** Debug용 CRT/MFC DLL(`mfc140ud.dll`,
`vcruntime140d.dll`, `msvcp140d.dll`, `ucrtbased.dll`)은 **재배포 불가**이고 깨끗한
PC에는 없다. Release는 재배포 가능한 런타임(`mfc140u.dll`, `msvcp140.dll`,
`vcruntime140.dll`)을 쓰므로 번들할 수 있다.

## 1. Release 빌드 (v143 툴셋, 지금까지와 동일)

Developer PowerShell for VS에서, 리포 루트(`C:\dev\CT-Viewer`):

```powershell
cmake --build build --config Release
```
(구성이 아직이면 먼저:
`cmake -B build -S . -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" -DVCPKG_OVERLAY_TRIPLETS=triplets -DVCPKG_TARGET_TRIPLET=x64-windows-v143`)

## 2. 독립 실행 폴더 만들기 (dist/)

```powershell
cmake --install build --config Release --prefix dist
```

`dist\` 에 다음이 모인다:
- `CTViewer.exe`
- VTK / DCMTK (+ 의존) 런타임 DLL — `$<TARGET_RUNTIME_DLLS>`로 자동 수집
- MSVC CRT + MFC 재배포 DLL — `InstallRequiredSystemLibraries`가 복사

이 `dist\` 폴더를 통째로 복사하면 **그 자체로 포터블 실행본**이다.

## 3-A. 포터블 zip (가장 간단)

```powershell
cpack --config build\CPackConfig.cmake -C Release
```
→ `CTViewer-0.1.0-win64.zip` 생성. 풀어서 `CTViewer.exe` 실행.

## 3-B. Setup.exe (Inno Setup)

1. [Inno Setup](https://jrsoftware.org/isdl.php) 설치
2. `installer\CTViewer.iss` 를 Inno Setup Compiler로 열고 **Build**
3. → `installer\Output\CTViewerSetup.exe` 생성 (dist\ 내용을 설치)

## 4. ★ 깨끗한 Windows 10 검증 (필수, §8.3)

**개발 도구가 없는** 깨끗한 Win10 VM에서 반드시 1회 검증한다 (여기서 가장 많이 막힘):

- [ ] zip 풀거나 Setup.exe 설치 후 `CTViewer.exe` 실행 → 다크 4분할 창이 뜬다
- [ ] File → Open DICOM Directory → 샘플 로드 → 3방향 표시
- [ ] 휠 스크롤 / WL·WW 드래그 / 거리·HU 측정 동작
- [ ] "**~.dll을 찾을 수 없습니다**" 오류가 없다
  - 뜨면 그 DLL 이름을 확인 → 원인은 대개: (a) Debug로 패키징함(→Release로),
    (b) 특정 vcpkg DLL 누락(→ `dist\`에 있는지 확인), (c) VC++ 런타임 누락
    (→ MFC/UCRT 재배포가 `dist\`에 복사됐는지 확인)
- [ ] `vcredist` 미설치 상태에서도 실행되는지 (app-local DLL로 자립하는지) 확인

## 5. 납품 체크리스트 (부록 B / N3)

- [ ] `Setup.exe` 또는 포터블 zip
- [ ] 소스 코드 원본 (이 리포)
- [ ] 빌드 환경 설정 문서 (`BUILD.md` — vcpkg·CMake·VS·v143 절차)
- [ ] 배포 문서 (이 파일)
- [ ] 깨끗한 Win10 구동 검증 기록 (위 §4 체크 결과)
