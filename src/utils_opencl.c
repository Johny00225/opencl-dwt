//  Name:        utils_opencl.c
//  Date:        2026-10-23
//  Author:      Jan Štěpánek <xstepaj00>


#include "utils_opencl.h"


coefficients_t image_to_coefficients(const image_t *image)
{
    coefficients_t result = {0};

    result.width = image->width;
    result.height = image->height;

    size_t count = (size_t)result.width * result.height;

    result.data = malloc(count * sizeof(cl_int));

    if (result.data == NULL) {
        return result;
    }

    for (size_t i = 0; i < count; i++) {
        result.data[i] = (cl_int)image->data[i];
    }

    return result;
}


image_t coefficients_to_image(const coefficients_t *coeff, gray maxval)
{
    image_t result = {0};

    if (coeff == NULL || coeff->data == NULL ||
        coeff->width == 0 || coeff->height == 0 ||
        coeff->width > INT_MAX || coeff->height > INT_MAX ||
        maxval == 0 || maxval > 65535 ||
        (size_t)coeff->height >
            SIZE_MAX / sizeof(gray) / coeff->width) {
                fprintf(stderr, "fail 1\n");
        return result;
    }

    result.width = (int)coeff->width;
    result.height = (int)coeff->height;
    result.maxval = maxval;

    size_t count = (size_t)result.width * result.height;

    result.data = malloc(count * sizeof(gray));

    if (result.data == NULL) {
        fprintf(stderr, "fail 2\n");
        return result;
    }

    for (size_t i = 0; i < count; i++) {
        cl_int value = coeff->data[i];

        // verify that the reconstructed pixel is valid
        if (value < 0 || value > (cl_int)maxval) {
            free(result.data);
            result.data = NULL;
            if (value < 0) {
                fprintf(stderr, "fail 3: %d\n", value);
            }
            if (value > (cl_int)maxval) {
                fprintf(stderr, "fail 4: %d\n", value);
            }
            return result;
        }

        result.data[i] = (gray)value;
    }

    return result;
}


int write_coefficients_pgm(FILE *file, coefficients_t coeff, gray original_maxval)
{
    size_t width = coeff.width;
    size_t height = coeff.height;

    if (!file || !coeff.data || width == 0 || height == 0 ||
        width > INT_MAX || height > INT_MAX ||
        original_maxval == 0 ||
        height > SIZE_MAX / sizeof(gray) / width) {
        return -1;
    }

    // dimensions of the approximation subband
    size_t ll_width = (width + 1) / 2;
    size_t ll_height = (height + 1) / 2;

    image_t image = {
        .width = (int)width,
        .height = (int)height,
        .maxval = 255,
        .data = malloc(width * height * sizeof(gray))
    };

    if (image.data == NULL) {
        return -1;
    }

    // find maximum absolute detail coefficient
    int64_t max_abs = 0;

    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            if (x < ll_width && y < ll_height)
                continue;

            int64_t value = coeff.data[y * width + x];
            int64_t magnitude = value < 0 ? -value : value;

            if (magnitude > max_abs)
                max_abs = magnitude;
        }
    }

    // convert coefficients to grayscale
    for (size_t y = 0; y < height; y++) {
        for (size_t x = 0; x < width; x++) {
            size_t index = y * width + x;
            int64_t value = coeff.data[index];
            int64_t pixel;

            if (x < ll_width && y < ll_height) {
                // Approximation: preserve original brightness
                pixel = value * 255 / original_maxval;
            } else {
                // Detail: zero corresponds to middle gray
                pixel = max_abs == 0
                    ? 128
                    : 128 + 127 * value / max_abs;
            }

            // Clamp to valid PGM range
            if (pixel < 0)
                pixel = 0;
            if (pixel > 255)
                pixel = 255;

            image.data[index] = (gray)pixel;
        }
    }

    write_pgm(file, image);

    free(image.data);

    return ferror(file) ? -1 : 0;
}


void check(cl_int error, const char *operation)
{
    if (error != CL_SUCCESS) {
        fprintf(
            stderr,
            "%s failed with OpenCL error %d\n",
            operation,
            error
        );

        exit(EXIT_FAILURE);
    }
}


cl_int opencl_init(opencl_t *cl)
{
    cl_int err;

    *cl = (opencl_t){0};

    err = clGetPlatformIDs(1, &cl->platform, NULL);
    if (err != CL_SUCCESS)
        return err;

    err = clGetDeviceIDs(
        cl->platform, CL_DEVICE_TYPE_GPU,
        1, &cl->device, NULL
    );
    if (err != CL_SUCCESS)
        return err;

    cl->context = clCreateContext(
        NULL, 1, &cl->device,
        NULL, NULL, &err
    );
    if (err != CL_SUCCESS)
        return err;

    cl->queue = clCreateCommandQueue(
        cl->context, cl->device, 0, &err
    );

    return err;
}


cl_int opencl_build(opencl_t *cl, const char *source)
{
    cl_int err;

    cl->program = clCreateProgramWithSource(
        cl->context, 1, &source, NULL, &err
    );
    if (err != CL_SUCCESS)
        return err;

    return clBuildProgram(
        cl->program, 1, &cl->device,
        NULL, NULL, NULL
    );
}


void opencl_launch_kernel(
    opencl_t *cl,
    cl_kernel kernel,
    cl_mem input,
    cl_mem output,
    cl_uint width,
    cl_uint height,
    cl_uint axis)
{
    check(
        clSetKernelArg(
            kernel,
            0,
            sizeof(cl_mem),
            &input
        ),
        "clSetKernelArg(0)"
    );

    check(
        clSetKernelArg(
            kernel,
            1,
            sizeof(cl_mem),
            &output
        ),
        "clSetKernelArg(1)"
    );

    check(
        clSetKernelArg(
            kernel,
            2,
            sizeof(cl_uint),
            &width
        ),
        "clSetKernelArg(2)"
    );

    check(
        clSetKernelArg(
            kernel,
            3,
            sizeof(cl_uint),
            &height
        ),
        "clSetKernelArg(3)"
    );

    check(
        clSetKernelArg(
            kernel,
            4,
            sizeof(cl_uint),
            &axis
        ),
        "clSetKernelArg(4)"
    );

    size_t global[2] = {
        axis ? (size_t)width : ((size_t)width + 1) / 2,
        axis ? ((size_t)height + 1) / 2 : (size_t)height
    };
    fprintf(stderr, "global[0] = %lld, global[1] = %lld\n", global[0], global[1]);
    check(
        clEnqueueNDRangeKernel(
            cl->queue,
            kernel,
            2,
            NULL,
            global,
            NULL,
            0,
            NULL,
            NULL
        ),
        "clEnqueueNDRangeKernel"
    );
}


void find_platforms(cl_uint *platform_count, cl_platform_id **platforms)
{
    check(
        clGetPlatformIDs(
            0,
            NULL,
            platform_count
        ),
        "clGetPlatformIDs"
    );

    printf("Platforms found: %u\n", *platform_count);

    if (platform_count == 0) {
        fprintf(stderr, "No OpenCL platforms found.\n");
        exit(EXIT_FAILURE);
    }

    *platforms = malloc(sizeof(cl_platform_id) * *platform_count);

    check(
        clGetPlatformIDs(
            *platform_count,
            *platforms,
            NULL
        ),
        "clGetPlatformIDs"
    );
}


void find_gpu(
    cl_int *error,
    cl_uint platform_count,
    cl_platform_id **platforms,
    cl_device_id *device,
    cl_platform_id *selected_platform)
{
    for (cl_uint i = 0; i < platform_count; ++i) {

        cl_uint device_count = 0;

        *error = clGetDeviceIDs(
            (*platforms)[i],
            CL_DEVICE_TYPE_GPU,
            0,
            NULL,
            &device_count
        );

        if (*error == CL_DEVICE_NOT_FOUND)
            continue;

        check(*error, "clGetDeviceIDs");

        if (device_count > 0) {

            check(
                clGetDeviceIDs(
                    (*platforms)[i],
                    CL_DEVICE_TYPE_GPU,
                    1,
                    device,
                    NULL
                ),
                "clGetDeviceIDs"
            );

            *selected_platform = (*platforms)[i];
            break;
        }
    }

    if (!(*device)) {
        fprintf(stderr, "No OpenCL GPU found.\n");
        free(*platforms);
        exit(EXIT_FAILURE);
    }
}


void print_gpu_info(cl_platform_id selected_platform, cl_device_id device)
{
    char platform_name[256];
    char device_name[256];

    check(
        clGetPlatformInfo(
            selected_platform,
            CL_PLATFORM_NAME,
            sizeof(platform_name),
            platform_name,
            NULL
        ),
        "clGetPlatformInfo"
    );

    check(
        clGetDeviceInfo(
            device,
            CL_DEVICE_NAME,
            sizeof(device_name),
            device_name,
            NULL
        ),
        "clGetDeviceInfo"
    );

    printf("Platform: %s\n", platform_name);
    printf("Device:   %s\n", device_name);
}


void build_program(cl_int *error, cl_program *program, cl_device_id *device)
{
    *error =
        clBuildProgram(
            *program,
            1,
            device,
            NULL,
            NULL,
            NULL
        );

    if (*error != CL_SUCCESS) {

        size_t log_size = 0;

        clGetProgramBuildInfo(
            *program,
            *device,
            CL_PROGRAM_BUILD_LOG,
            0,
            NULL,
            &log_size
        );

        char *log = malloc(log_size + 1);

        clGetProgramBuildInfo(
            *program,
            *device,
            CL_PROGRAM_BUILD_LOG,
            log_size,
            log,
            NULL
        );

        log[log_size] = '\0';

        fprintf(stderr, "\nOpenCL build error:\n%s\n", log);

        free(log);

        exit(EXIT_FAILURE);
    }
}


cl_int *uchar_to_clint(const long n, const unsigned char *in)
{
    cl_int *out = malloc(sizeof(cl_int) * n);
    
    for (int i = 0; i < n; i++) {
        out[i] = (cl_int)in[i];
    }

    return out;
}

unsigned char *clint_to_uchar(const long n, const cl_int *in)
{
    unsigned char *out = malloc(sizeof(unsigned char) * n);
    
    for (int i = 0; i < n; i++) {
        out[i] = (unsigned char)in[i];
    }

    return out;
}
