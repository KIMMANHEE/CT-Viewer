#pragma once

#include "DicomTypes.h"

// Docked left panel: patient metadata (key/value) on top, series list below.
// M0 shows placeholder rows; M1 fills these from parsed DICOM tags (기획서 §7).
class CLeftPanel : public CDockablePane
{
    DECLARE_DYNAMIC(CLeftPanel)

public:
    CLeftPanel() noexcept = default;

    // Called by M1 to populate patient metadata rows.
    void SetPatientField(const CString& key, const CString& value);
    void ClearPatientInfo();
    void SetSeriesSummary(const CString& text);
    void SetSeriesList(const std::vector<SeriesEntry>& series, int selected);

protected:
    CListCtrl m_patientInfo;   // 2-column report: field / value
    CListCtrl m_seriesList;    // series thumbnails/labels (icons added in M1)

    void LayoutChildren();
    void SeedPlaceholders();

    afx_msg int  OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg void OnSeriesClick(NMHDR* pNMHDR, LRESULT* pResult);

    DECLARE_MESSAGE_MAP()
};
