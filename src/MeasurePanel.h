#pragma once

#include "ViewEvents.h"

// Docked right panel listing completed measurements (mockup "Measurement" panel):
// distances (mm) and HU probes, most-recent last.
class CMeasurePanel : public CDockablePane
{
    DECLARE_DYNAMIC(CMeasurePanel)

public:
    CMeasurePanel() noexcept = default;

    void AddMeasurement(const MeasurementInfo& m);
    void Clear();

protected:
    CListCtrl m_list;   // #, Type, View, Value

    afx_msg int  OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSize(UINT nType, int cx, int cy);

    DECLARE_MESSAGE_MAP()
};
