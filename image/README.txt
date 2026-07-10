CT DICOM 샘플 패키지 (뷰어 개발/테스트용)
================================================

[1] CT_series_abdomen_101slices.zip  ★ 메인 테스트 데이터
    - 복부 CT, 동맥기(arterial), 101 슬라이스, 512×512
    - PixelSpacing 0.684mm / SliceThickness 5mm / Z span 500mm (연속 볼륨)
    - Rescale slope=1, intercept=-1024 → HU = pixel + (-1024)
    - HU 범위 -1024~2042 (공기/물/뼈 모두 포함)
    - Photometric MONOCHROME2, 12bit stored, unsigned
    - Transfer Syntax: Explicit VR Little Endian (무압축, 파싱 쉬움)
    - 용도: 슬라이스 스크롤, WL/WW, MPR(3방향), 실제 픽셀간격 기반 거리측정
    - 출처: C4KC-KiTS (TCIA) / CC BY 3.0 — 압축파일 내 CITATION.txt 참조

[2] CT_single_slice_GE.dcm  (파싱/HU 검증용 최소 파일)
    - GE CT 단일 슬라이스 128×128, signed pixel, intercept -1024
    - HU -896~1167, MONOCHROME2

[3] CT_enhanced_multiframe_2frame.dcm  (엣지 케이스)
    - Enhanced CT, 512×512, NumberOfFrames=2 (멀티프레임)
    - PixelSpacing/Rescale가 Per-Frame Functional Group 안에 존재
      → 최상위 태그가 아닌 시퀀스에서 읽어야 함 (파서 견고성 테스트)

[4] 미리보기 PNG
    - CT_single_slice_preview.png : 좌=soft tissue(WL40/WW400), 우=bone(WL500/WW2000)
    - CT_series_scroll_preview.png : 복부 시리즈 4개 슬라이스 (soft tissue)

--------------------------------------------------
뷰어에서 반드시 처리해야 하는 핵심 DICOM 태그
--------------------------------------------------
  (0028,0010/0011) Rows / Columns
  (0028,0030)      PixelSpacing          → mm/pixel, 거리측정
  (0018,0050)      SliceThickness
  (0020,0032)      ImagePositionPatient  → 슬라이스 정렬(z), MPR
  (0020,0037)      ImageOrientationPatient
  (0028,1052/1053) RescaleIntercept/Slope→ HU = SV*slope + intercept
  (0028,1050/1051) WindowCenter/Width    → 초기 WL/WW (다중값 가능)
  (0028,0004)      PhotometricInterpretation (MONOCHROME1은 반전 필요)
  (0028,0100/0101) BitsAllocated/BitsStored
  (0028,0103)      PixelRepresentation   → 0=unsigned,1=signed
  (0002,0010)      TransferSyntaxUID     → 압축(JPEG/RLE) 여부 판단

--------------------------------------------------
추가 CT 전체 시리즈 (브라우저에서 클릭 다운로드)
--------------------------------------------------
카탈로그: https://saga-it.com/dicom/samples  (CC-BY, 가입 불필요)
  - 흉부 CT (NLST)      ~150 슬라이스 / 45MB : files/ct-lung-screening-nlst/series.zip
  - 흉부 CT (LIDC-IDRI) ~250 슬라이스 / 68MB : files/ct-chest-lidc-idri/series.zip
  - 췌장 CT (Pancreas)  ~200 슬라이스 / 50MB : files/ct-pancreas-pancreas-ct/series.zip

대규모 아카이브:
  - TCIA / NBIA : https://www.cancerimagingarchive.net  (NBIA 다운로더 필요)
  - GDCM 테스트 데이터 : https://sourceforge.net/projects/gdcm/files/gdcmData/
  - Aliza 데이터셋 : https://www.aliza-dicom-viewer.com/download/datasets
  (참고: OsiriX 라이브러리는 현재 프리미엄 멤버십 필요)
