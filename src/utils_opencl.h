//  Name:        utils_opencl.h
//  Date:        2026-10-23
//  Author:      Jan Štěpánek <xstepaj00>


#ifndef _UTILS_OPENCL_HEADER
#define _UTILS_OPENCL_HEADER


#define CL_TARGET_OPENCL_VERSION 120

#include <stdio.h>
#include <stdlib.h>

#include "CL/opencl.h"
#include "utils.h"


typedef struct {
    cl_platform_id platform;
    cl_device_id device;

    cl_context context;
    cl_command_queue queue;
    cl_program program;
} opencl_t;

typedef struct {
    cl_int *data;
    cl_uint width;
    cl_uint height;
} coefficients_t;

coefficients_t image_to_coefficients(const image_t *image);
image_t coefficients_to_image(const coefficients_t *coeff, gray maxval);
int write_coefficients_pgm(FILE *file, coefficients_t coeff, gray original_maxval);

void check(cl_int error, const char *operation);
cl_int opencl_init(opencl_t *cl);
cl_int opencl_build(opencl_t *cl, const char *source);
void opencl_launch_kernel(
    opencl_t *cl,
    cl_kernel kernel,
    cl_mem input,
    cl_mem output,
    cl_uint width,
    cl_uint height,
    cl_uint axis);

void find_platforms(cl_uint *platform_count, cl_platform_id **platforms);
void find_gpu(
    cl_int *error,
    cl_uint platform_count,
    cl_platform_id **platforms,
    cl_device_id *device,
    cl_platform_id *selected_platform);

void print_gpu_info(cl_platform_id selected_platform, cl_device_id device);
void build_program(cl_int *error, cl_program *program, cl_device_id *device);

cl_int *uchar_to_clint(const long n, const unsigned char *in);
unsigned char *clint_to_uchar(const long n, const cl_int *in);

#endif