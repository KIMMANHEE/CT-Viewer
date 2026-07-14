#pragma once

#include <vtkSmartPointer.h>
#include "DicomTypes.h"

class vtkImageData;   // forward-declared; full type only needed in the .cpp

// Loads a directory of DICOM files into a single 3D volume whose scalars are
// Hounsfield Units (기획서 §6). Slices are stacked in ImagePositionPatient(z)
// order. Returns nullptr on failure with a human-readable reason in `error`.
//
// M1 scope: uncompressed 16-bit CT series (the main abdomen test data).
// Compressed transfer syntaxes / enhanced multiframe are follow-ups (기획서 §7,§9).
class DicomSeriesLoader
{
public:
    // Scan a directory and group files into series (metadata only, fast).
    static void ScanDirectory(const CString& directory, std::vector<SeriesEntry>& out);

    // Load a specific series (its file list) into an HU volume.
    static vtkSmartPointer<vtkImageData> LoadSeries(const std::vector<CString>& files,
                                                    DicomVolumeMeta& meta,
                                                    CString& error);

    // Convenience: scan `directory` and load its largest series.
    static vtkSmartPointer<vtkImageData> Load(const CString& directory,
                                              DicomVolumeMeta& meta,
                                              CString& error);
};
