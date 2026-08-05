# CT DICOM Viewer — 오프라인 Windows 의료영상 뷰어

> 의료용 CT(DICOM) 영상을 3방향 단면(Axial/Sagittal/Coronal)과 3D 볼륨으로
> 확인하고, 거리(mm)·HU 값을 측정하는 **오프라인 스탠드얼론 Windows 데스크톱 뷰어**

| 항목 | 내용 |
|------|------|
| **분류** | 의료영상(PACS-style) 데스크톱 애플리케이션 |
| **역할** | 기획 · 아키텍처 설계 · 전체 구현 · 빌드/배포 |
| **기술 스택** | C++17 · MFC · **DCMTK**(DICOM 파싱) · **VTK**(렌더/측정) · CMake · vcpkg |
| **플랫폼** | Windows 10 이상 (오프라인 완결 구동) |
| **배포 형태** | 포터블 zip + Inno Setup 기반 `Setup.exe` (모든 런타임 DLL 번들) |
| **규모** | C++ 소스 약 2,600 LOC · 15개 클래스 파일 · 커밋 59개 / PR 26건 |
| **기간** | 2026-07 (착수 → M0~M4 마일스톤 순차 완료) |

---

## 1. 프로젝트 개요

인터넷이 없는 오프라인 병원/연구 환경에서, 저장된 CT DICOM 시리즈를 열어
**세 방향 단면을 동시에 보고 기본 계측을 수행**하는 심플·직관적인 뷰어를
요구받았다. 상용 PACS의 복잡함 없이 "열기 → 3분할 표시 → 스크롤/밝기 조절 →
거리·HU 측정"이라는 핵심 워크플로만 빠르고 안정적으로 제공하는 것이 목표였다.

핵심 제약은 두 가지였다.

1. **오프라인 스탠드얼론** — 외부 런타임/DLL 의존 시 전부 번들해 깨끗한 Windows
   10에서 그대로 실행되어야 한다.
2. **의료영상 정확성** — 거리는 실제 픽셀 간격(mm) 기반이어야 하고, HU 값은
   Rescale(slope/intercept)을 정확히 적용해야 한다.

---

## 2. 요구사항 → 구현 매핑

클라이언트 기능 요구사항(F1~F3)을 그대로 추적 가능한 단위로 구현했다.

| 요구사항 | 구현 내용 | 핵심 클래스 |
|---------|----------|------------|
| **F1-1** DICOM 디렉토리/시리즈 로딩 | 폴더 스캔 → `SeriesInstanceUID`로 그룹핑 → 시리즈 브라우저에서 클릭 로드 | `DicomSeriesLoader`, `CLeftPanel` |
| **F1-2** 3방향 단면 3/4분할 동시 출력 | 단일 3D 볼륨에서 MPR(reslice)로 Axial/Sagittal/Coronal + 3D 4분할 | `CViewportContainer`, `CVtkRenderView` |
| **F1-3** 환자 메타데이터 표시 | 이름/ID/성별·나이/촬영일/장비 파싱 → 좌측 패널 | `DicomSeriesLoader::ReadMeta` |
| **F2-1** 휠 슬라이스 스크롤 | 마우스 휠 → 슬라이스 인덱스 이동, 코너 오버레이 갱신 | `CVtkRenderView::OnVtkEvent` |
| **F2-2** 드래그 WL/WW 조절 | 좌드래그 실시간 밝기/대비 + 중앙 HUD 팝업 | `vtkInteractorStyleImage` + HUD |
| **F2-3** Zoom / Pan | 우드래그 확대·축소, 중드래그 이동 | `vtkImageViewer2` |
| **F3-1** 거리(mm) 측정 | 두 점 클릭 → spacing 기반 mm 자동 산출(녹색 오버레이) | `vtkDistanceWidget` |
| **F3-2** HU 값 표시 | 픽셀 클릭 → 볼륨 스칼라(HU) 조회 | `vtkCellPicker` |
| **F3-3** 오버레이 표시 + 초기화 | 우측 측정 결과 패널 누적 + 전체 Clear | `CMeasurePanel` |
| **N1** 오프라인 스탠드얼론 | DLL 자동 수집 번들 + CRT/MFC 재배포 포함 | CMake install / CPack |
| **N2** Windows 10+ | `x64-windows` 타깃, DPI-aware | — |
| **N3** 산출물 | 소스 + 빌드 문서 + 배포 문서 + Setup.exe | `BUILD.md`, `DEPLOY.md` |

---

## 3. 아키텍처 — "단일 볼륨, 다중 뷰" 데이터 파이프라인

이 프로젝트의 설계 핵심은 **"HU를 데이터 원천에 고정하고, 하나의 3D 볼륨을 여러 뷰가
공유한다"** 는 것이다.

```
[DICOM 디렉토리]
      │  DCMTK: 시리즈 스캔 · SeriesInstanceUID 그룹핑
      ▼
[정렬된 슬라이스 목록]  ← ImagePositionPatient(z)로 정렬
      │  DCMTK: 픽셀 디코딩 + Rescale 적용 (HU = SV·slope + intercept)
      ▼
[vtkImageData 3D 볼륨]  ← 스칼라 = HU(VTK_SHORT)
      │                    spacing = (PixelSpacing_x, y, SpacingBetweenSlices)
      ├───────────────┬───────────────┬─────────────────┐
      ▼               ▼               ▼                 ▼
 [Axial (XY)]    [Sagittal (YZ)]  [Coronal (XZ)]   [3D Volume]
 vtkImageViewer2 (슬라이스/WL·WW 내장)              vtkSmartVolumeMapper
      │               │               │
      └── 공유: WL/WW · 슬라이스 인덱스 · 크로스헤어 좌표
             측정: vtkDistanceWidget(mm) · vtkCellPicker(HU)
             표시: vtkCornerAnnotation 오버레이

전체 렌더 = VTK RenderWindow → MFC 자식 CWnd(HWND)에 임베드 (4개 뷰포트)
```

### 왜 이 설계인가 — 상위집합(Superset) 전략

요구사항의 "기 저장된 3방향 단면을 불러와"라는 문장은 두 해석이 가능했다.

- **시나리오 A**: 3방향이 이미 별도 시리즈로 저장 → 그대로 2D 표시(MPR 불필요)
- **시나리오 B**: Axial 볼륨 하나에서 나머지 방향을 **재구성(MPR)** → VTK 필수

**B용 파이프라인(볼륨 적층 + reslice)을 만들면 A는 자동으로 커버**된다는 점에 착안해
B를 기본 전제로 설계했다. 덕분에 클라이언트 확인 결과가 어느 쪽이든 **데이터 모델을
갈아엎는 재작업이 발생하지 않는다.** 실제 제공된 테스트 데이터(복부 CT 101장 단일
볼륨)도 정확히 시나리오 B였다.

### HU를 데이터 원천에 고정한 이유

DCMTK로 읽은 원시 픽셀에 rescale을 적용해 `vtkImageData`의 스칼라 자체를 HU로
만든다. 이렇게 하면 이후 WL/WW·거리·HU 표시가 **모두 같은 좌표계·같은 값**을
쓰므로 변환을 반복할 필요가 없고, 측정 정확도 버그가 원천 차단된다.

---

## 4. 기술적 도전과 해결

포트폴리오로서 가장 의미 있는 부분. 이 프로젝트의 난이도는 알고리즘이 아니라
**MFC-VTK 통합 · DICOM 엣지 케이스 · 빌드/배포**에 있었다.

### 4-1. MFC ↔ VTK 임베드 (HWND 방식)

최신 VTK에서 MFC 지원 모듈(`vtkGUISupportMFC`)이 deprecated 추세라, 이에 의존하지
않고 **VTK RenderWindow를 MFC 자식 `CWnd`의 HWND에 직접 부모-자식으로 결합**했다.

- `AfxRegisterWndClass(CS_OWNDC ...)` — 안정적인 OpenGL 컨텍스트를 위해 `CS_OWNDC`
- `renderWindow->SetParentId(GetSafeHwnd())` — VTK 렌더 윈도우를 MFC 창에 부모 지정
- `OnSize`에서 VTK 자식 윈도우를 `MoveWindow`로 클라이언트 영역에 정합
- `OnEraseBkgnd`에서 배경 지우기 억제 → VTK가 전 영역을 그리므로 깜빡임 제거
- `vtk_module_autoinit` — VTK 9 오브젝트 팩토리 초기화 누락 시 창이 검게 나오는
  문제 방지

### 4-2. Enhanced 멀티프레임 CT 파싱 (엣지 케이스)

일반 CT는 슬라이스당 파일 1개지만, Enhanced CT는 **한 파일에 여러 프레임**이 담기고
PixelSpacing·Rescale·위치 같은 지오메트리가 최상위 태그가 아니라
**Per-Frame / Shared Functional Groups Sequence 안에** 있다. 최상위에서 못 찾으면
시퀀스를 파고들도록 3단 폴백(per-frame → shared → top-level)을 구현했다.

```cpp
// per-frame → shared functional group → top level 순으로 rescale 탐색
if (GetSeqItem(frame,  DCM_PixelValueTransformationSequence, pvt) ||
    GetSeqItem(shared, DCM_PixelValueTransformationSequence, pvt)) { ... }
else { /* 최상위 데이터셋에서 fallback */ }
```

### 4-3. 압축 Transfer Syntax 대응

무압축(Explicit VR LE)뿐 아니라 압축 시리즈도 열리도록 JPEG / JPEG-lossless / RLE
디코더 코덱을 등록하고, 로드 시 `chooseRepresentation(EXS_LittleEndianExplicit)`으로
native LE 표현으로 변환해 픽셀 배열에 안전하게 접근한다.

### 4-4. signed/unsigned · MONOCHROME · 클램핑

`PixelRepresentation`으로 signed(Sint16)/unsigned를 구분하고, HU 변환 결과를
short 범위로 클램핑해 오버플로를 방지한다. 슬라이스는 `ImagePositionPatient(z)`로
정렬하고, z 간격이 없으면 `SliceThickness`로 대체해 볼륨 spacing을 결정한다.

### 4-5. 3방향 크로스헤어 동기화

한 뷰에서 클릭한 위치를 세 평면이 공유하도록 구현했다. 이미지 픽셀 위가 아니어도
동작하도록 **`vtkWorldPointPicker`** 로 클릭을 슬라이스 평면에 투영하고, 각 뷰가
자기 축(Axial=Z, Coronal=Y, Sagittal=X)으로 해당 슬라이스를 이동시킨다.

- **버그 & 해결**: 크로스헤어 선이 슬라이스 평면과 z-fighting으로 가려지는 문제가
  있었다. 평행 투영이라 화면 위치는 그대로 유지되므로, 선을 **카메라 방향으로
  살짝 오프셋**시켜 항상 이미지 위에 보이게 했다.

### 4-6. 3D 볼륨 렌더링 (4번째 패널)

`vtkSmartVolumeMapper`(GPU/CPU 백엔드 자동 선택)로 실제 레이캐스팅 볼륨 렌더링을
구현했다. CT용 색상 전이 함수(공기→검정, 연조직→살색, 뼈→흰색)와 불투명도 램프를
설정하고, **`+`/`-` 키로 밀도 중심(HU)을 실시간 조절**해 연조직/뼈 강조를 전환한다.

### 4-7. 빌드 · 오프라인 배포 (실제 최대 리스크)

- **VS2026 MSVC ↔ VTK 빌드 충돌**: VS2026 최신 STL이 `stdext::checked_array_iterator`를
  삭제했는데 VTK 9.3 내장 fmt가 이를 사용해 Debug 빌드가 깨졌다.
  → **커스텀 v143 트리플릿**(`triplets/x64-windows-v143.cmake`)으로 의존성을 v143
  툴셋으로 빌드해 회피. 앱 자체는 VS2026 기본 툴셋으로 빌드(바이너리 호환).
- **MSVC CP949 오파싱**: 한글 주석이 든 소스를 시스템 코드페이지로 잘못 해석해
  C2001/C1057이 발생 → `/utf-8` 플래그로 소스/실행 charset을 UTF-8로 고정.
- **DCMTK 링크 에러(LNK1104)**: 레거시 `${DCMTK_LIBRARIES}`가 경로 없는 이름만
  나열 → **imported target `DCMTK::DCMTK`** 로 링크해 해결.
- **오프라인 번들**: `$<TARGET_RUNTIME_DLLS>`로 VTK/DCMTK DLL 자동 수집,
  `InstallRequiredSystemLibraries`로 MFC/UCRT 재배포 DLL을 exe 옆에 배치.
  Debug CRT는 재배포 불가이므로 **반드시 Release로 패키징**하도록 문서화.

---

## 5. GUI 구성

```
┌─────────────────────────────────────────────────────────┐
│ 메뉴 · 툴바: [Open] │ [3-Split][4-Split][Crosshair] │     │
│                     [Length][HU][Clear]                  │
├──────────┬──────────────────────────────────────────────┤
│ 환자정보  │  ┌───────────┐  ┌───────────┐               │
│ 이름/ID   │  │ Axial(Top)│  │Sagittal   │               │
│ 성별/나이 │  └───────────┘  └───────────┘   측정결과     │
│ 촬영일    │  ┌───────────┐  ┌───────────┐   패널        │
│ 장비      │  │Coronal    │  │ 3D Volume │  (거리/HU 누적)│
│ 시리즈목록│  └───────────┘  └───────────┘               │
├──────────┴──────────────────────────────────────────────┤
│ 상태바: X/Y · HU · Zoom% · WL/WW · Mode                  │
└─────────────────────────────────────────────────────────┘
```

- **다크 테마**(Office2007 Obsidian Black) — 의료영상 판독에 적합한 저휘도 배경
- 좌측 도킹 패널: 환자 메타데이터 + 시리즈 브라우저(클릭 전환)
- 우측 도킹 패널: 측정 결과 누적 리스트(#/Type/View/Value)
- 코너 오버레이: 뷰 이름 · WL/WW · 슬라이스 번호(Im 45/101)
- 라이브 상태바: 커서 위치의 HU·Zoom·WL/WW 실시간 readout
- 측정 색상 관례: 거리선=녹색, 크로스헤어=앰버, HU=우상단 표시

---

## 6. 개발 마일스톤

| 단계 | 목표 | 완료 기준 |
|------|------|----------|
| **M0** 골격 | vcpkg 빌드 체계 + MFC 4분할 창에 VTK 임베드 | 다크 4분할 셸 렌더 |
| **M1** 로딩·MPR | 시리즈 로딩 → HU 볼륨 적층 → 3방향 동시 출력 + 환자정보 | 복부 101장 로드→3방향 표시 |
| **M2** 조작 | 휠 스크롤 · 드래그 WL/WW · Zoom/Pan · 오버레이 | 세 뷰 조작 정상 |
| **M3** 측정 | 거리(mm) · HU · 오버레이/초기화 | 계측 동작 + 결과 패널 |
| **M4** 배포 | 오프라인 exe 패키징(zip/Setup.exe) + 문서 | 번들 규칙 + 배포 문서 완료 |

각 마일스톤을 별도 PR로 분리해 리뷰·머지(총 26개 PR)하며 점진적으로 완성했다.

---

## 7. 산출물

- **소스 코드** — C++17, MFC/DCMTK/VTK, CMake + vcpkg 매니페스트로 재현 가능한 빌드
- **`BUILD.md`** — vcpkg·CMake·VS·v143 툴셋 빌드 절차 (트러블슈팅 포함)
- **`DEPLOY.md`** — 포터블 zip / Inno Setup `Setup.exe` 패키징 + 클린 Win10 검증 체크리스트
- **`CT_DICOM_Viewer_기획서.md`** — 기획·아키텍처 핸드오프 문서
- **테스트 데이터** — 복부 CT 101장, GE 단일 슬라이스, Enhanced 멀티프레임(엣지 케이스)

---

## 8. 기여 · 성과 요약

- 요구사항 F1~F3 + 비기능 N1~N3을 **마일스톤 단위로 전량 구현**
- **MFC-VTK 임베드, Enhanced 멀티프레임 파싱, 압축 코덱, 크로스헤어 동기, 3D 볼륨
  렌더링** 등 의료영상 뷰어의 핵심 난제를 직접 해결
- **오프라인 스탠드얼론 배포 파이프라인**(DLL 자동 번들 + 재배포 런타임)을 CMake/CPack로
  구성, 인터넷 없는 환경에서 완결 구동
- VS2026/MSVC · UTF-8 · DCMTK 링크 등 **실전 빌드 리스크를 트러블슈팅하고 문서화**하여
  재현 가능한 인수 산출물로 마감

---

## 9. 배운 점

- **상위집합 설계의 힘**: 불확실한 요구사항(A/B 시나리오) 앞에서 상위집합을 먼저
  구현하면, 어느 쪽으로 확정돼도 재작업이 없다.
- **데이터 원천 정규화**: HU를 파이프라인 입구에서 고정하니 이후 모든 기능이 단순해지고
  정확성 버그가 사라졌다.
- **데스크톱 네이티브의 진짜 난이도는 배포에 있다**: 알고리즘보다 DLL 의존성·툴셋
  호환·재배포 런타임이 프로젝트의 성패를 갈랐고, 이를 초기에 뚫는 것이 핵심이었다.
</content>
</invoke>
