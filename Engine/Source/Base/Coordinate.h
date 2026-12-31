#ifndef ENGINE_SOURCE_BASE_COORDINATE_H
#define ENGINE_SOURCE_BASE_COORDINATE_H

float CoordinateGetAspectCompensation();
float CoordinateGetAspectRatio();
void CoordinateSetAspectRatio(float aspect);
void DDCToNDC(float ddcx, float ddcy, float* ndcx, float* ndcy);
float DDCToNDCHeight(float ddcy);
float DDCToNDCWidth(float ddcx);
void NDCToDDC(float ndcx, float ndcy, float* ddcx, float* ddcy);
float NDCToDDCHeight(float ndcy);
float NDCToDDCWidth(float ndcx);

// INLINED (names inferred): the numbers of scripts and XML, in units of which the screen has 1024 across at an
// aspect compensation of 1. Heights go through the same conversion.
inline float UIToDDCWidth(float value) {
    return NDCToDDCWidth(value / (CoordinateGetAspectCompensation() * 1024.0f));
}

inline float DDCToUIWidth(float ddcx) {
    return DDCToNDCWidth(CoordinateGetAspectCompensation() * 1024.0f * ddcx);
}

#endif
