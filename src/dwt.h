//  Name:        dwt.h
//  Date:        2026-10-28
//  Author:      Jan Štěpánek <xstepaj00>


#ifndef _DWT_HEADER
#define _DWT_HEADER


#include "utils.h"
#include "utils_opencl.h"


void lifting_2d(opencl_t *cl, cl_kernel kernel, coefficients_t image, int inverse);

#endif