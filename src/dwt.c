//  Name:        dwt.h
//  Date:        2026-10-28
//  Author:      Jan Štěpánek <xstepaj00>


#include "dwt.h"


void lifting_2d(opencl_t *cl, cl_kernel kernel, coefficients_t image, int inverse)
{
    cl_int error;

    size_t count = (size_t)image.width * (size_t)image.height;
    size_t bytes = count * sizeof(cl_int);

    cl_mem input =clCreateBuffer(
        cl->context,
        CL_MEM_READ_WRITE | CL_MEM_COPY_HOST_PTR,
        bytes,
        image.data,
        &error
    );
    check(error, "clCreateBuffer(image.data)");

    cl_mem output = clCreateBuffer(
        cl->context,
        CL_MEM_READ_WRITE,
        bytes,
        NULL,
        &error
    );
    check(error, "clCreateBuffer()");

    fprintf(stderr, "lifting image[%d][%d] on axis %d\n", image.width, image.height, inverse ? 1 : 0);
    opencl_launch_kernel(cl, kernel, input, output, image.width, image.height, inverse ? 1 : 0);
    fprintf(stderr, "lifting image[%d][%d] on axis %d\n", image.width, image.height, inverse ? 0 : 1);
    opencl_launch_kernel(cl, kernel, output, input, image.width, image.height, inverse ? 0 : 1);

    check(
        clEnqueueReadBuffer(
            cl->queue,
            input,
            CL_TRUE,
            0,
            bytes,
            image.data,
            0,
            NULL,
            NULL
        ),
        "clEnqueueReadBuffer"
    );

    check(clReleaseMemObject(input), "clReleaseMemObject(input)");
    check(clReleaseMemObject(output), "clReleaseMemObject(output)");
}
