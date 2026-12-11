
#ifndef CUDA_STUB_H
#define CUDA_STUB_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>


#define __global__
#define __device__
#define __host__
#define __shared__

typedef int cudaError_t;
#define cudaSuccess 0

inline const char *cudaGetErrorString(cudaError_t e)
{
    return e == cudaSuccess ? "cudaSuccess" : "CUDA stub error";
}

struct dim3 {
    unsigned int x, y, z;
    dim3(unsigned int xx = 1, unsigned int yy = 1, unsigned int zz = 1)
        : x(xx), y(yy), z(zz) {}
};


inline dim3 cuda_fake_blockIdx(0, 0, 0);
inline dim3 cuda_fake_threadIdx(0, 0, 0);
inline dim3 cuda_fake_blockDim(1, 1, 1);
#define blockIdx  cuda_fake_blockIdx
#define threadIdx cuda_fake_threadIdx
#define blockDim  cuda_fake_blockDim

enum cudaMemcpyKind {
    cudaMemcpyHostToDevice,
    cudaMemcpyDeviceToHost,
    cudaMemcpyDeviceToDevice
};

struct cudaDeviceProp {
    char name[256];
    int  multiProcessorCount;
};

inline cudaError_t cudaGetDevice(int *device)
{
    if (device) *device = 0;
    return cudaSuccess;
}

inline cudaError_t cudaGetDeviceProperties(cudaDeviceProp *prop, int device)
{
    (void)device;
    if (prop) {
        snprintf(prop->name, sizeof prop->name,
                 "CPU CUDA stub (editor/IntelliSense mode - not a real GPU)");
        prop->multiProcessorCount = 1;
    }
    return cudaSuccess;
}

inline cudaError_t cudaMalloc(void **ptr, size_t bytes)
{
    if (!ptr) return 1;
    *ptr = malloc(bytes ? bytes : 1);
    return *ptr ? cudaSuccess : 1;
}


template <typename T>
inline cudaError_t cudaMalloc(T **ptr, size_t bytes)
{
    return cudaMalloc(reinterpret_cast<void **>(ptr), bytes);
}

inline cudaError_t cudaFree(void *ptr)
{
    free(ptr);
    return cudaSuccess;
}

inline cudaError_t cudaMemcpy(void *dst, const void *src, size_t bytes,
                              cudaMemcpyKind kind)
{
    (void)kind;
    if (dst && src && bytes) memcpy(dst, src, bytes);
    return cudaSuccess;
}


struct cuda_stub_event { struct timespec when; };
typedef cuda_stub_event *cudaEvent_t;

inline cudaError_t cudaEventCreate(cudaEvent_t *event)
{
    if (!event) return 1;
    *event = (cudaEvent_t)malloc(sizeof(cuda_stub_event));
    return *event ? cudaSuccess : 1;
}

inline cudaError_t cudaEventRecord(cudaEvent_t event, void *stream = 0)
{
    (void)stream;
    if (event) clock_gettime(CLOCK_MONOTONIC, &event->when);
    return cudaSuccess;
}

inline cudaError_t cudaEventSynchronize(cudaEvent_t event)
{
    (void)event;
    return cudaSuccess;  
}

inline cudaError_t cudaEventElapsedTime(float *ms, cudaEvent_t begin,
                                        cudaEvent_t end)
{
    if (!ms || !begin || !end) return 1;
    double d = (double)(end->when.tv_sec - begin->when.tv_sec) * 1000.0
             + (double)(end->when.tv_nsec - begin->when.tv_nsec) / 1000000.0;
    *ms = (float)d;
    return cudaSuccess;
}

inline cudaError_t cudaEventDestroy(cudaEvent_t event)
{
    free(event);
    return cudaSuccess;
}

inline cudaError_t cudaDeviceSynchronize(void)
{
    return cudaSuccess;
}

#endif 
