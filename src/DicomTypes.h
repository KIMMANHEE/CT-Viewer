#pragma once

#include <vector>

// One DICOM series found in a directory (grouped by SeriesInstanceUID).
struct SeriesEntry
{
    CString seriesUID;
    CString description;
    CString modality;
    int     rows = 0;
    int     cols = 0;
    int     imageCount = 0;        // total images (files, or frames for enhanced)
    std::vector<CString> files;    // full paths belonging to this series
};

// Posted by the series list (left panel) to the main frame; wParam = series index.
#define WM_APP_SERIES_SELECTED (WM_APP + 1)

// Plain metadata carried out of the DICOM loader to the UI layer.
// Deliberately free of VTK/DCMTK types so MFC files (MainFrame) can include it
// without pulling in those heavy headers.
struct DicomVolumeMeta
{
    CString patientName;
    CString patientId;
    CString sex;
    CString age;
    CString studyDate;
    CString modality;
    CString device;        // manufacturer / model
    CString seriesDesc;

    int width  = 0;        // columns
    int height = 0;        // rows
    int slices = 0;

    double spacingX = 1.0; // mm/pixel (columns)
    double spacingY = 1.0; // mm/pixel (rows)
    double spacingZ = 1.0; // mm between slices

    double windowLevel = 40.0;   // suggested initial WL (HU)
    double windowWidth = 400.0;  // suggested initial WW (HU)
};
