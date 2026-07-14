#pragma once

#include <memory>

class vtkImageData;   // forward-declared; full type only in the .cpp
class vtkObject;      // for the VTK observer callback signature
class IViewListener;  // reports measurements up to the MFC UI
class ICrosshairSink; // reports a picked 3D point for cross-view sync

// A single VTK-backed viewport embedded in an MFC child window.
//
// Embed strategy (기획서 §8.2): we do NOT use the deprecated vtkGUISupportMFC.
// Instead the VTK render window is parented to this CWnd's HWND via the generic
// vtkRenderWindow::SetParentId API (the factory yields a vtkWin32OpenGLRenderWindow
// on Windows), and a vtkRenderWindowInteractor drives interaction. VTK headers are
// confined to the .cpp through a pImpl so the Windows min/max / GetClassName macro
// conflicts never leak into the rest of the MFC shell.
class CVtkRenderView : public CWnd
{
public:
    enum class ViewKind { Axial, Sagittal, Coronal, Volume3D };

    CVtkRenderView() noexcept;
    ~CVtkRenderView() override;

    // Create the child window and bring up the VTK pipeline.
    BOOL CreateEmbedded(CWnd* pParent, ViewKind kind, UINT nID);

    // Where completed measurements are reported (right panel).
    void SetListener(IViewListener* listener) { m_listener = listener; }

    // Crosshair sync (2b).
    void SetCrosshairSink(ICrosshairSink* sink) { m_crosshairSink = sink; }
    void SetCrosshairMode(bool on);
    void SetCrosshairWorld(double x, double y, double z); // sync slice + draw crosshair
    void ClearCrosshair();

    // Show a real HU volume, sliced according to this view's ViewKind
    // (Axial=XY, Coronal=XZ, Sagittal=YZ). No-op for the 3D view.
    void ShowVolume(vtkImageData* volume, double windowLevel, double windowWidth);

    // 3D volume rendering (only for the Volume3D view): ray-cast the HU volume
    // with a CT transfer function and a trackball camera.
    void ShowVolumeRendering(vtkImageData* volume);

    // Measurement (M3): left-click probes the HU value at the clicked voxel.
    void SetHuProbeMode(bool on);
    // Arm a new distance (mm) measurement: the user then clicks two points.
    void AddDistanceMeasurement();
    void ClearMeasurements();

    void RenderNow();

protected:
    afx_msg int  OnCreate(LPCREATESTRUCT lpCreateStruct);
    afx_msg void OnSize(UINT nType, int cx, int cy);
    afx_msg BOOL OnEraseBkgnd(CDC* pDC);
    void PostNcDestroy() override;

    DECLARE_MESSAGE_MAP()

private:
    struct Impl;
    std::unique_ptr<Impl> m_impl;
    ViewKind m_kind = ViewKind::Axial;
    IViewListener* m_listener = nullptr;
    ICrosshairSink* m_crosshairSink = nullptr;

    void InitVtk();
    void ShutdownVtk();
    void UpdateOverlay();   // refresh corner annotations from current viewer state
    void SetIsoValue(double v);   // 3D isosurface threshold (HU)
    static void OnVtkEvent(vtkObject* caller, unsigned long eid, void* clientData, void* callData);
    static void OnDistanceEvent(vtkObject* caller, unsigned long eid, void* clientData, void* callData);
    static void On3DKeyEvent(vtkObject* caller, unsigned long eid, void* clientData, void* callData);
    static const char* KindLabel(ViewKind kind);
};
