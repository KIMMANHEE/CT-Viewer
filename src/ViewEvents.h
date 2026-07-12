#pragma once

// A completed measurement reported from a viewport up to the UI (right panel).
struct MeasurementInfo
{
    int     kind;      // 0 = distance (mm), 1 = HU probe
    CString viewName;  // "Axial (Top)", ...
    double  value;     // mm for distance, HU for probe
};

// Implemented by the main frame; a viewport calls it when something happens
// that the surrounding MFC UI should reflect. Kept free of VTK types.
class IViewListener
{
public:
    virtual ~IViewListener() = default;
    virtual void OnMeasurementAdded(const MeasurementInfo& m) = 0;
    virtual void OnMeasurementsCleared() = 0;
};
