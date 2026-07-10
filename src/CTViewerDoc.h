#pragma once

// Empty document for the SDI framework. This is a pure viewer, so the document
// currently holds no state; the loaded volume will live in a dedicated data
// model wired up in M1 (DicomSeriesLoader / VolumeBuilder).
class CCTViewerDoc : public CDocument
{
    DECLARE_DYNCREATE(CCTViewerDoc)

protected:
    CCTViewerDoc() noexcept = default;

public:
    BOOL OnNewDocument() override;

    DECLARE_MESSAGE_MAP()
};
