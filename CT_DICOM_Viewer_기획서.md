# CT DICOM 뷰어 개발 기획·핸드오프 문서

> **문서 성격**: 개발 착수용 기획서 겸 Claude Code 핸드오프 문서
> **대상 독자**: 개발자(본인) + Claude Code(코드 생성 에이전트)
> **결정 스택**: MFC · C++ · DCMTK · VTK (Windows 데스크톱)
> **개발 전제**: **VTK 필수** 시나리오를 기본으로 설계·착수 (근거는 §4 참조)
> **작성 기준일**: 2026-07-10

---

## 0. 이 문서 사용법 (Claude Code 착수 가이드)

이 문서는 아래 순서로 활용한다.

1. §1~§3 으로 무엇을·어떤 스택으로 만드는지 합의한다.
2. §4 의 "VTK 필수 전제" 아키텍처를 기본 골격으로 삼는다.
3. §6 아키텍처와 §7 태그 표를 기준으로 데이터 파이프라인을 먼저 세운다.
4. §10 마일스톤의 **M0(골격)** 부터 순차 구현한다.
5. §11 의 작업 분담(에이전트 vs 사람)과 §12 리스크를 항상 참조한다.

> Claude Code에게 지시할 때는 "이 기획서 §6 데이터 흐름대로 DCMTK→vtkImageData(HU 스칼라)→vtkImageReslice 파이프라인을 먼저 만들어라"처럼 **섹션 번호로 범위를 고정**해서 지시하면 산출물이 안정적이다.

---

## 1. 프로젝트 개요

의료용 CT 영상(DICOM)을 로딩하여 3방향 단면(Axial/Top, Sagittal/Side, Coronal/Front)으로 확인하고 기본 수치(거리, HU)를 측정하는 **오프라인 Windows 데스크톱 뷰어**를 개발한다.

- **핵심 가치**: 3분할(또는 4분할) 화면 기반의 심플·직관적인 뷰어
- **필수 측정**: 두 점 간 거리(mm), 임의 픽셀의 HU 값
- **배포 형태**: 인터넷 없는 오프라인 환경에서 완결 구동되는 스탠드얼론 exe
- **호환**: Windows 10 이상

---

## 2. 요구사항

### 2.1 기능 요구사항

**F1. DICOM 파일 처리 및 화면 출력**

- [ ] F1-1. DICOM 디렉토리/시리즈 파일 로딩
- [ ] F1-2. 3방향(Axial, Sagittal, Coronal) 단면을 3분할(또는 4분할) 화면에 동시 출력
- [ ] F1-3. 환자 메타데이터(이름, 촬영일 등) 파싱 및 화면 표시

**F2. 뷰어 조작**

- [ ] F2-1. 마우스 휠로 각 단면 슬라이스 스크롤
- [ ] F2-2. 마우스 드래그로 실시간 Window Level / Window Width(밝기/대비) 조절
- [ ] F2-3. 마우스로 확대/축소(Zoom) 및 이동(Pan)

**F3. 영상 측정 및 분석**

- [ ] F3-1. 마우스 클릭 두 점 간 직선 거리(Length) 측정 (mm 단위)
- [ ] F3-2. 특정 픽셀 클릭 시 해당 위치 HU 값 표시
- [ ] F3-3. 측정 결과 오버레이 표시 및 초기화(삭제)

### 2.2 비기능 요구사항

- **N1. 오프라인 스탠드얼론**: 인터넷 연결 없는 Windows 환경에서 완전 구동. 외부 런타임/DLL 의존 시 전부 번들.
- **N2. 호환성**: Windows 10 이상.
- **N3. 산출물**: 설치 파일(Setup.exe) 또는 독립 실행형 exe + 소스 원본 + 빌드 환경 설정 문서.

---

## 3. 기술 스택 및 컴포넌트 역할

**언어/프레임워크**: C++ / MFC (GUI 셸) — 본인의 Visual C++/MFC/OpenCV 경력에 직결되는 정통 조합.

| 계층 | 라이브러리 | 역할 |
|------|-----------|------|
| **파싱** | DCMTK | 디렉토리/시리즈 스캔, 태그 추출(환자정보), 픽셀 디코딩, 압축 Transfer Syntax 해제 |
| **렌더/측정** | VTK | 2D 슬라이스 렌더, WL/WW, Zoom/Pan, MPR(reslice), 거리 위젯, HU 픽킹, 오버레이 주석, (선택) 3D 볼륨 렌더 |
| **GUI 셸** | MFC | 메뉴·툴바·도킹 4분할 레이아웃, VTK 렌더 윈도우 임베드, 이벤트 라우팅 |

### 3.1 DCMTK 핵심 API

- `DcmFileFormat` / `DcmDataset` — 파일 로딩과 태그 접근
- `DicomImage` (dcmimgle/dcmimage 모듈) — MONOCHROME1/2 처리, rescale, 픽셀 버퍼 획득
- 압축 대응: `dcmjpeg`(JPEG), `dcmjpls`(JPEG-LS), RLE 코덱 모듈을 **링크에 반드시 포함** (미포함 시 압축 시리즈 디코딩 실패)

### 3.2 VTK 핵심 클래스

- `vtkImageData` — 볼륨/슬라이스 데이터 컨테이너 (spacing/origin 지정, **스칼라를 HU로 저장**)
- `vtkImageReslice` — 볼륨에서 임의 평면 재구성 (MPR의 핵심)
- `vtkResliceImageViewer` 또는 `vtkImageViewer2` — 2D 슬라이스 뷰어 (스크롤·WL/WW 내장)
- `vtkInteractorStyleImage` — WL/WW·Zoom·Pan 기본 인터랙션
- `vtkDistanceWidget` — 두 점 거리 측정 (spacing 기반 mm 자동 산출)
- `vtkCellPicker` — 클릭 위치의 볼륨 인덱스 획득 → HU 스칼라 조회
- `vtkCornerAnnotation` — 모서리 오버레이(환자정보/WL·WW/슬라이스 번호)
- `vtkGenericOpenGLRenderWindow` — **MFC 임베드용 렌더 윈도우** (§8.2 참조)
- (선택) `vtkGPUVolumeRayCastMapper` — 4번째 패널 3D 볼륨 렌더링

---

## 4. ★ 개발 방향 분기: VTK 필수 vs 보조

스펙 문구 **"기 저장된 3방향 단면 영상을 불러와"** 는 두 가지로 해석될 수 있고, 해석에 따라 VTK의 역할과 전체 아키텍처가 달라진다. **본 프로젝트는 아래 §4.3 근거에 따라 "필수(시나리오 B)"를 기본 전제로 설계·착수한다.**

### 4.1 두 시나리오

- **시나리오 A — VTK 보조**: Axial/Sagittal/Coronal이 이미 **각각 독립된 3개 시리즈**로 저장되어 제공된다. 각 방향을 2D 스택으로 그대로 띄우면 되고, 재구성(MPR)이 필요 없다.
- **시나리오 B — VTK 필수**: **Axial 볼륨 하나만** 제공되고, Sagittal/Coronal은 그 볼륨에서 **재구성(MPR)** 해야 한다. → 이것이 VTK의 본질적 존재 이유. (제공된 테스트 데이터 §9가 정확히 이 케이스다.)

### 4.2 시나리오별 개발 방향 차이

| 항목 | 시나리오 A (보조) | 시나리오 B (필수) — **채택** |
|------|------------------|------------------------------|
| 데이터 모델 | 방향별 독립 2D 스택 3개 | **단일 3D 볼륨** 1개 (`vtkImageData`) |
| MPR/Reslice | 불필요 | **`vtkImageReslice` 필수** (2 평면 생성) |
| 3방향 커서 연동 | 각자 독립 (연동 약함) | 하나의 볼륨 좌표 공유 → **크로스헤어 연동 자연스러움** |
| 슬라이스 정렬 | 시리즈별 InstanceNumber | **ImagePositionPatient(z)로 볼륨 적층** |
| VTK 의존도 | 낮음 (위젯 편의만) — 이론상 VTK 없이 Direct2D/OpenGL 직접 렌더도 가능 | 높음 (렌더+재구성 핵심) |
| 메모리 | 상대적으로 가벼움 | 전체 볼륨 상주 (512×512×N×2byte) |
| 빌드 부담 | VTK 최소/생략 가능 | VTK 정식 포함 |
| 거리 측정 | 화면 내 2D 거리 | 볼륨 spacing 기반 정확한 mm |

### 4.3 왜 "필수(B)"를 기본 전제로 하는가

1. **상위집합(superset) 원칙**: B용 파이프라인(볼륨 적층 + reslice)을 만들어 두면, A(사전 저장된 슬라이스)는 **reslice 없이 뷰어에 바로 로드**만 하면 되므로 자동으로 커버된다. 반대로 A로 먼저 만들면 B 판명 시 데이터 모델을 뒤엎어야 한다.
2. **제공 샘플이 B**: 확보한 복부 CT는 Axial 101장 단일 볼륨이며 Sagittal/Coronal은 reslice로 생성해야 한다. 실데이터 기준으로도 B가 현실적.
3. **연동 UX 우위**: 단일 볼륨 좌표를 공유하면 3방향 크로스헤어·동기 스크롤이 자연스럽다. 임상 뷰어의 기대 동작에 부합.

> **착수 시 클라이언트 확인 1건**: "3방향이 이미 저장된 별도 영상인지, Axial 1개에서 재구성해야 하는지" 를 확인한다. A로 확정되더라도 B 아키텍처는 그대로 유효하므로 **재작업이 발생하지 않는다**(reslice 단계만 비활성화).

---

## 5. GUI 구성

**레이아웃**: 상단 메뉴·툴바 + 좌측 환자/시리즈 패널 + 중앙 2×2 뷰포트 + 하단 상태바.

```
┌───────────────────────────────────────────────────────────┐
│ 메뉴: 파일 | 보기 | 측정 | 도움말                              │
├───────────────────────────────────────────────────────────┤
│ 툴바: [열기][이동][확대][밝기/대비] | [거리][HU값] | [초기화][레이아웃] │
├──────────┬────────────────────────────────────────────────┤
│ 환자정보  │  ┌──────────────┐  ┌──────────────┐            │
│ 이름/ID   │  │ Axial (Top)  │  │ Sagittal(Side)│            │
│ 성별/나이 │  │  + 오버레이   │  │              │            │
│ 촬영일    │  └──────────────┘  └──────────────┘            │
│ 장비      │  ┌──────────────┐  ┌──────────────┐            │
│ ─────────│  │ Coronal(Front)│  │ 3D (Volume)  │            │
│ 시리즈목록│  │              │  │  (선택)       │            │
│ [썸네일]  │  └──────────────┘  └──────────────┘            │
├──────────┴────────────────────────────────────────────────┤
│ 상태바: X:.. Y:.. | HU:.. | Zoom:..% | WL/WW | 마우스 모드    │
└───────────────────────────────────────────────────────────┘
```

**각 뷰포트 오버레이(모서리)**

- 좌상단: 환자명 / ID
- 우상단: 뷰 종류(Axial/Sagittal/Coronal) / 촬영일
- 좌하단: WL / WW, Zoom %
- 우하단: 슬라이스 번호(예: Im 45/120), 스케일바
- 가장자리: 방향 표시 문자(A/P/L/R/S/I)

**측정 오버레이 색상 관례**: 거리선=녹색, HU 프로브=적색/황색.

**레이아웃 토글**: 3분할 ↔ 4분할(4번째=3D 또는 미사용) 전환.

---

## 6. 아키텍처 / 데이터 흐름 (VTK 필수 기준)

```
[DICOM 디렉토리]
      │  DCMTK: 시리즈 스캔·정렬
      ▼
[정렬된 슬라이스 목록]   ← ImagePositionPatient(z) 기준 정렬
      │  DCMTK: 픽셀 디코딩 + Rescale 적용
      ▼
[vtkImageData 3D 볼륨]   ← 스칼라 = HU (SV*slope + intercept)
      │                     spacing = (PixelSpacing_x, y, SliceThickness/Spacing)
      │                     origin  = 첫 슬라이스 ImagePositionPatient
      ├───────────────┬───────────────┬─────────────────┐
      ▼               ▼               ▼                 ▼
 [Axial 뷰어]    [Sagittal 뷰어]  [Coronal 뷰어]    [3D VR (선택)]
 vtkImageReslice(축평면 3종) → vtkResliceImageViewer / vtkImageViewer2
      │               │               │
      │  공유: WL/WW, 슬라이스 인덱스, 크로스헤어 위치
      │
      ├─ 조작: vtkInteractorStyleImage (Zoom/Pan), 휠 스크롤, 드래그 WL/WW
      ├─ 측정: vtkDistanceWidget (mm)  /  HU: vtkCellPicker → 스칼라 조회
      └─ 표시: vtkCornerAnnotation (오버레이)

전체 렌더 윈도우 = vtkGenericOpenGLRenderWindow
      └─ MFC 자식 CWnd(HWND)에 임베드 (4개 뷰포트)
```

**설계 원칙**

1. **HU를 데이터 원천에 고정**: DCMTK로 읽은 픽셀에 rescale을 적용해 `vtkImageData` 스칼라 자체를 HU로 만든다. 이후 WL/WW·측정·HU 표시가 전부 단순해진다(변환 반복 제거).
2. **단일 볼륨, 다중 뷰**: 하나의 `vtkImageData`를 3개 뷰가 공유 → 메모리 절약 + 좌표 동기화.
3. **채팅/오케스트레이션 불필요**: 이 프로젝트는 순수 뷰어이므로 별도 상태머신/서버 계층 없이 MFC 이벤트 → VTK 파이프라인 직결 구조로 단순 유지.

---

## 7. 반드시 처리해야 하는 핵심 DICOM 태그

| Tag | 이름 | 용도 / 주의 |
|-----|------|------------|
| (0028,0010)(0028,0011) | Rows / Columns | 이미지 크기 |
| (0028,0030) | PixelSpacing | mm/pixel — **거리 측정 정확도의 핵심** |
| (0018,0050) | SliceThickness | 슬라이스 두께 |
| (0018,0088) | SpacingBetweenSlices | 슬라이스 간격(있으면 우선 사용) |
| (0020,0032) | ImagePositionPatient | **슬라이스 z 정렬·볼륨 적층·MPR** |
| (0020,0037) | ImageOrientationPatient | 방향 코사인(방향 문자·reslice) |
| (0028,1052) | RescaleIntercept | **HU = SV·slope + intercept** |
| (0028,1053) | RescaleSlope | 상동 |
| (0028,1050)(0028,1051) | WindowCenter / Width | 초기 WL/WW (**다중값 가능** → 배열 처리) |
| (0028,0004) | PhotometricInterpretation | **MONOCHROME1은 표시 반전 필요** |
| (0028,0100)(0028,0101) | BitsAllocated / BitsStored | 비트 심도 |
| (0028,0103) | PixelRepresentation | 0=unsigned, 1=signed |
| (0002,0010) | TransferSyntaxUID | **압축(JPEG/JPEG-LS/RLE) 여부 판단** |
| (0010,0010)(0010,0020) | PatientName / PatientID | 오버레이 표시 |
| (0008,0020)(0008,0060) | StudyDate / Modality | 오버레이 표시 |

**Enhanced(멀티프레임) CT 주의**: PixelSpacing·Rescale 등이 최상위가 아니라 **Per-Frame Functional Group Sequence** 안에 있을 수 있다. 최상위에서 못 찾으면 시퀀스를 파고들어야 한다(테스트 데이터에 이 케이스 포함 — §9).

---

## 8. 빌드 · 의존성 · 배포 (★ 실제 최대 리스크)

> 이 프로젝트의 난이도는 알고리즘이 아니라 **빌드/의존성/배포**에 있다. 초반에 여기부터 뚫는다.

### 8.1 의존성 관리 — vcpkg 강력 권장

- 소스 직접 빌드 대신 **vcpkg 프리빌드** 사용: `vcpkg install dcmtk vtk`
- `vcpkg.json` 매니페스트로 버전 고정 (재현 가능한 빌드)
- VTK는 vcpkg로도 빌드 시간이 길지만 관리 가능. DCMTK는 코덱 feature(예: `dcmtk[...]`) 포함 여부 확인.

### 8.2 MFC ↔ VTK 임베드

- 최신 VTK에서 MFC 지원 모듈(`vtkGUISupportMFC`)이 빠지거나 deprecated되는 추세.
- 안전한 방식: **`vtkGenericOpenGLRenderWindow` + MFC 자식 `CWnd`(HWND) 결합**.
- 주의: 메시지 루프, OpenGL 컨텍스트 생성/소멸 타이밍, 리사이즈 처리, 4개 뷰포트 각 인터랙터 연결.

### 8.3 오프라인 스탠드얼론 exe (N1)

- Qt의 windeployqt 같은 자동 배포 도구가 없음 → VTK/DCMTK **DLL 수동 번들** 또는 정적 링크.
- 정적 링크 시 라이선스·빌드 복잡도 증가, 동적 링크 시 DLL 누락 위험 → **택1 후 초기에 검증**.
- **깨끗한 Windows 10 VM(개발 도구 미설치)** 에서 초반에 배포 테스트 1회 필수. (여기서 막히는 경우가 가장 흔함 — VC++ 재배포 런타임, DLL 누락 등)
- 설치 형태: 독립 실행형(폴더+exe) 또는 Inno Setup 등으로 Setup.exe 패키징.

---

## 9. 테스트 데이터 (확보 완료)

패키지로 제공됨. 실제·익명화·CC-BY 데이터.

| 파일 | 용도 | 특성 |
|------|------|------|
| `CT_series_abdomen_101slices.zip` | **메인**: 스크롤·MPR·측정 | 복부 CT 101장, 512×512, PixelSpacing 0.684mm, 두께 5mm, Z 500mm 연속, HU −1024~2042, 무압축(Explicit VR LE) |
| `CT_single_slice_GE.dcm` | 파싱/HU 검증 | GE 단일 슬라이스 128², signed, intercept −1024 |
| `CT_enhanced_multiframe_2frame.dcm` | **엣지 케이스** | Enhanced CT, 2프레임, 메타데이터가 Per-Frame Functional Group에 존재 |

- 메인 데이터 HU 변환: `HU = 픽셀값 − 1024` (slope 1, intercept −1024)
- 무압축이라 초기 파이프라인 검증에 최적. 압축 대응은 이후 별도 검증.
- **착수 즉시 이 데이터로 파싱 정합성(HU·윈도잉)부터 검증** → 엣지 케이스를 먼저 털어낸다.

**추가 시리즈(브라우저 클릭 다운로드, 필요 시)**: 카탈로그 `https://saga-it.com/dicom/samples` — 흉부(NLST ~150), 흉부(LIDC ~250), 췌장(~200). 대규모 아카이브는 TCIA/NBIA.

---

## 10. 개발 마일스톤 (착수일 +1개월)

> **핵심**: 첫 3~4일 안에 **골격(M0)** 을 세운다. 파이프라인이 뚫리면 나머지는 그 위에 얹는 작업.

| 단계 | 기간 | 목표 | 완료 기준(DoD) |
|------|------|------|----------------|
| **M0. 골격** | Day 1–4 | 빌드 체계 + "MFC 창에 VTK 렌더 + DCMTK로 한 슬라이스 로딩" | vcpkg 빌드 성공, MFC 4분할 창에 CT 1장 표시 |
| **M1. 로딩·3분할** | ~2주차 | 시리즈 로딩, 볼륨 적층, 3방향(MPR) 동시 출력, 환자정보 표시 | 복부 데이터 101장 로드→Axial/Sagittal/Coronal 표시 |
| **M2. 조작** | ~3주차 | 휠 스크롤, 드래그 WL/WW, Zoom/Pan | 세 뷰에서 조작 정상, 오버레이 갱신 |
| **M3. 측정** | ~4주차 | 거리(mm), HU 표시, 오버레이/초기화 | 거리·HU 정확도 검증(알려진 값과 대조) |
| **M4. 배포·인수** | 4주차 말 | 오프라인 exe 패키징, 클린 VM 검증, 문서 | Setup.exe/독립 exe가 클린 Win10에서 구동 |

- 스펙 명시 마일스톤: **2주 내 로딩+분할 출력**, **4주 내 측정+테스트 완료**, **1개월 내 납품**.

---

## 11. Claude Code 작업 가이드

### 11.1 역할 분담

| Claude Code가 담당 | 사람(개발자)이 담당 |
|--------------------|--------------------|
| vcpkg 매니페스트, CMakeLists, 프로젝트 스캐폴드 | Visual Studio 실제 빌드·컴파일/링커 에러 해결 |
| DCMTK 로더, 볼륨 적층, reslice 파이프라인 코드 | **렌더된 GUI 눈으로 확인**(WL/WW 감도, 오버레이 위치, 스크롤 동작) |
| VTK 위젯 배선(거리/HU/오버레이) | **HU·거리 정확성 도메인 판단**(알려진 값 대조) |
| 이벤트 핸들러, 리팩터링 | DLL 번들링·클린 VM 배포 검증 |
| 태그 파싱 엣지 케이스 대응 코드 | 클라이언트 피드백 반영 우선순위 결정 |

> **원칙**: Claude Code는 코드를 대신 짜지만 **시각·상호작용 검증과 의료영상 정확성 판단은 사람이 쥔다**. GUI는 터미널에서 볼 수 없으므로, 매 단계 exe를 띄워 확인·피드백하는 루프가 필수.

### 11.2 착수 작업 순서(권장 프롬프트 흐름)

1. "이 기획서 §8.1 기준 `vcpkg.json` + `CMakeLists.txt` + MFC 4분할 골격을 만들어라" (M0)
2. "§6 데이터 흐름대로 DCMTK 시리즈 로더 → `vtkImageData`(HU 스칼라) 적층까지 구현" (M1)
3. "§3.2 클래스로 3방향 reslice 뷰어 + 크로스헤어 연동" (M1)
4. "§7 태그로 환자정보 오버레이(`vtkCornerAnnotation`)" (M1)
5. "F2 조작(휠/드래그 WL·WW/Zoom·Pan) 배선" (M2)
6. "F3 측정(`vtkDistanceWidget`, `vtkCellPicker` HU) + 초기화" (M3)
7. "§8.3 오프라인 배포 스크립트 + DLL 번들" (M4)

---

## 12. 리스크 및 대응

| 리스크 | 영향 | 대응 |
|--------|------|------|
| VTK/DCMTK 소스 빌드 지연 | 착수 지체 | **vcpkg 프리빌드** 사용, M0에서 선제 해결 |
| MFC-VTK 임베드 난항 | 골격 지연 | `vtkGenericOpenGLRenderWindow`+HWND 방식 고정, 최소 예제부터 |
| 오프라인 DLL 누락 | 납품 실패 | **클린 Win10 VM 조기 배포 테스트**, 재배포 런타임 포함 확인 |
| 압축 Transfer Syntax 미대응 | 일부 데이터 로드 실패 | dcmjpeg/dcmjpls/RLE 코덱 링크 포함 |
| Enhanced 멀티프레임 태그 위치 | 파싱 실패 | Per-Frame Functional Group 파싱 경로 구현(§7) |
| 시나리오 A/B 불확실 | 재작업 우려 | **B(필수)로 설계** → A라도 재작업 없음(§4.3) |
| GUI 검증 병목 | 반복 지연 | 사람 in-the-loop 리뷰를 매 단계 고정 |

---

## 부록 A. 참고 링크

- 테스트 데이터 카탈로그: https://saga-it.com/dicom/samples (CC-BY)
- TCIA / NBIA: https://www.cancerimagingarchive.net
- GDCM 테스트 데이터: https://sourceforge.net/projects/gdcm/files/gdcmData/
- DCMTK: https://dicom.offis.de/dcmtk / https://support.dcmtk.org
- VTK: https://vtk.org (예제: Examples/GUI, ImageProcessing, Widgets)
- vcpkg: https://vcpkg.io

## 부록 B. 산출물 체크리스트 (N3)

- [ ] 설치 파일(Setup.exe) 또는 독립 실행형 exe
- [ ] 소스 코드 원본
- [ ] 빌드 환경 설정 문서(vcpkg·CMake·VS 버전, 빌드 절차)
- [ ] 클린 Windows 10 구동 검증 기록
