#pragma once
#if defined(_WIN32)
#define FD_API extern "C" __declspec(dllexport)
#else
#define FD_API extern "C" __attribute__((visibility("default")))
#endif
// Accept only the build-verified model, plus one 48-row monochrome plane.
// Returns the number of timesteps written, or zero for rejected input.
FD_API int fdLine(const unsigned char* model,int size,const float* pixels,int count,
                  int* labels,float* scores,int capacity);
FD_API int fdAlphabet(int* offset);
#undef FD_API
