//  Name:        main.c
//  Date:        2026-10-16
//  Author:      Jan Štěpánek <xstepaj00>


#include "main.h"


int main(int argc, char** argv)
{
    args_t args = {0};
    parse_args(argc, argv, &args);

    FILE *in_file = fopen(args.in_file, "rb");

    if (in_file == NULL) {
        perror("Cannot open image");
        return 1;
    }

    image_t image = read_pgm(in_file);
    fclose(in_file);

    coefficients_t coeff = image_to_coefficients(&image);
    if (coeff.data == NULL || image.data == NULL) {
        return EXIT_FAILURE;
    }

    cl_int error;
    opencl_t cl;

    check(opencl_init(&cl), "opencl_init");


    // create kernel

    char *source = read_file("kernels/lifting_scheme.cl");
    check(opencl_build(&cl, source), "opencl_build");

    cl_kernel lifting = clCreateKernel(cl.program, "lifting_scheme", &error);
    check(error, "clCreateKernel");

    cl_kernel inverse_lifting = clCreateKernel(cl.program, "inverse_lifting_scheme", &error);
    check(error, "clCreateKernel");


    // run kernel

    if (args.test) {
        fprintf(stderr, "test: lifting + inverse\n");
        lifting_2d(&cl, lifting, coeff, 0);
        lifting_2d(&cl, inverse_lifting, coeff, 1);
    } else if (args.inverse) {
        lifting_2d(&cl, inverse_lifting, coeff, 1);
    } else {
        lifting_2d(&cl, lifting, coeff, 0);
    }


    // output result

    FILE *out_file = fopen(args.out_file, "wb");

    if (out_file == NULL) {
        perror("Cannot create file");
        free(image.data);
        return EXIT_FAILURE;
    }

    if (args.test) {
        fprintf(stderr, "Converting coeff to image\n");
        image_t reconstructed = coefficients_to_image(&coeff, image.maxval);
        if (reconstructed.data == NULL) {
            return EXIT_FAILURE;
        }

        fprintf(stderr, "Writing result from lifting + inverse\n");
        write_pgm(out_file, reconstructed);
        fclose(out_file);

        check_output(args);
    } else if (args.inverse) {
        fprintf(stderr, "Writing result from inverse\n");
        write_pgm(out_file, image);
        fclose(out_file);
    } else {
        fprintf(stderr, "Writing result from lifting\n");
        write_coefficients_pgm(out_file, coeff, image.maxval);
        fclose(out_file);
    }


    // Cleanup

    free(image.data);
    free(coeff.data);


    clReleaseKernel(lifting);
    clReleaseProgram(cl.program);

    clReleaseCommandQueue(cl.queue);
    clReleaseContext(cl.context);

    free(source);
    //free(platforms);

    return EXIT_SUCCESS;
}