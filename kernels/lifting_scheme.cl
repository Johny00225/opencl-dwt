inline int floor_div(int n, int divisor)
{
    // divisor must be positive
    int q = n / divisor;
    int r = n % divisor;

    return q - (r < 0);
}


inline int detail(
    __global const int *input,
    size_t item_count,
    size_t base,
    size_t stride,
    size_t item)
{
    int l = item - 1;
    int r = (item == item_count - 1) ? l : item + 1; // right edge -> mirror left sample

    int e_l = input[base + l * stride];
    int e_r = input[base + r * stride];
    int o = input[base + item * stride];

    return o - floor_div(e_l + e_r, 2);
}


// calculate both approximation and detail
// width and height must be positive
// axis != 1 -> left to right
// axis == 1 -> top to bottom
__kernel void lifting_scheme(
    __global const int *input,
    __global int *output,
    uint width,
    uint height,
    uint axis)
{
    size_t x = get_global_id(0);
    size_t y = get_global_id(1);

    int vertical = (axis == 1);

    size_t line_count = vertical ? width : height;
    size_t item_count = vertical ? height : width;

    size_t approx_count = (item_count + 1) / 2;

    size_t line = vertical ? x : y;
    size_t k    = vertical ? y : x;

    if (line >= line_count || k >= approx_count) {
        return;
    }

    size_t stride = vertical ? width : 1; // direction of offset/neighbors
    size_t base = vertical ? line : line * width; // line[0]

    size_t item = 2 * k;
    size_t index = base + item * stride;

    if (item_count == 1) {
        output[base] = input[index];
        return;
    }

    int d_l, d_r; // detail for neighbors

    // detail
    if (item == 0) {
        // left/top edge -> mirror right detail
        d_r = detail(input, item_count, base, stride, item + 1);
        d_l = d_r;
    } else {
        d_l = detail(input, item_count, base, stride, item - 1);
        if (item == item_count - 1) {
            // right/bottom edge -> mirror left detail
            d_r = d_l;
        } else {
            d_r = detail(input, item_count, base, stride, item + 1);
        }
    }

    // approximation
    int a = input[index] + floor_div(d_l + d_r + 2, 4);

    // map approximation coefficients to left/top half of output
    output[base + k * stride] = a;

    // map detail coefficients to right/bottom half of output
    // right edge (for odd lenghts) has no right detail
    if (item < item_count - 1) {
        output[base + (approx_count + k) * stride] = d_r;
    }

    //printf("done");
}


inline int reconstruct_even(
    __global const int *input,
    size_t base,
    size_t stride,
    size_t approx_count,
    size_t detail_count,
    size_t k)
{
    int a = input[base + k * stride];

    if (detail_count == 0) {
        return a;
    }

    size_t detail_base = base + approx_count * stride;

    // symmetric boundary extension
    size_t l = (k == 0) ? 0 : k - 1;
    size_t r = (k < detail_count) ? k : detail_count - 1;

    int d_l = input[detail_base + l * stride];
    int d_r = input[detail_base + r * stride];

    return a - floor_div(d_l + d_r + 2, 4);
}


__kernel void inverse_lifting_scheme(
    __global const int *input,
    __global int *output,
    uint width,
    uint height,
    uint axis)
{
    size_t x = get_global_id(0);
    size_t y = get_global_id(1);

    int vertical = (axis == 1);

    size_t line_count = vertical ? width : height;
    size_t item_count = vertical ? height : width;

    size_t approx_count = (item_count + 1) / 2;
    size_t detail_count = item_count / 2;

    size_t line = vertical ? x : y;
    size_t k    = vertical ? y : x;

    if (line >= line_count || k >= approx_count) {
        return;
    }

    size_t stride = vertical ? width : 1;
    size_t base = vertical ? line : line * width;

    size_t item = 2 * k;
    size_t index = base + item * stride;

    int x_l = reconstruct_even(input, base, stride, approx_count, detail_count, k);

    output[index] = x_l;

    if (k >= detail_count) {
        // right edge -> no corresponding odd sample
        return;
    }

    // mirror the current sample at the boundary
    int x_r = x_l;

    // only calculate if 
    if (k + 1 < approx_count) {
        x_r = reconstruct_even(input, base, stride, approx_count, detail_count, k + 1);
    }

    int d = input[base + (approx_count + k) * stride];

    // reconstruct odd sample
    output[index + stride] = d + floor_div(x_l + x_r, 2);
}
