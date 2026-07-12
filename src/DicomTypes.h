#pragma once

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
