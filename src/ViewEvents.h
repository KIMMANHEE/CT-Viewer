#pragma once

// A completed measurement reported from a viewport up to the UI (right panel).
struct MeasurementInfo
{
    int     kind;      // 0 = distance (mm), 1 = HU probe
    CString viewName;  // "Axial (Top)", ...
    double  value;     // mm for distance, HU for probe
};

// Live readout under the mouse cursor, for the status bar (기획서 §5).
struct CursorReadout
{
    bool   valid = false;   // cursor is over the image
    int    ix = 0, iy = 0, iz = 0;
    double hu = 0.0;
    double zoomPercent = 100.0;
    double wl = 0.0, ww = 0.0;
};

// Implemented by the main frame; a viewport calls it when something happens
// that the surrounding MFC UI should reflect. Kept free of VTK types.
class IViewListener
{
public:
    virtual ~IViewListener() = default;
    virtual void OnMeasurementAdded(const MeasurementInfo& m) = 0;
    virtual void OnMeasurementsCleared() = 0;
    virtual void OnCursorReadout(const CursorReadout& r) = 0;
};

// A viewport reports a picked 3D world point here so the container can sync the
// other planar views' slices and crosshairs to that location.
class ICrosshairSink
{
public:
    virtual ~ICrosshairSink() = default;
    virtual void OnCrosshairPicked(double x, double y, double z) = 0;
};
