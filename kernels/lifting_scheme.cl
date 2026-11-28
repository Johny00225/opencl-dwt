inline int floor_div(int n, int divisor)
{
    // divisor must be positive
    int q = n / divisor;
    int r = n % divisor;

    return q - (r < 0);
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

    size_t line = vertical ? x : y;
    size_t item = 2 * (vertical ? y : x);

    size_t line_count = vertical ? width : height;
    size_t item_count = vertical ? height : width;

    size_t approx_item_count = (item_count + 1) / 2;

    if (line >= line_count || item >= item_count) {
        //printf("stop: item == %d\n", item);
        return;
    }

    size_t stride = vertical ? width : 1; // direction of offset/neighbors

    size_t base = vertical ? line : line * width; // line[0]
    size_t offset = item * stride; // every even item of line

    size_t index = base + offset;

    int center = (int)input[index];

    if (item_count == 1) {
        output[base] = center;
        return;
    }

    int d_l, d_r; // detail for neighbors of center

    // detail
    if (item == 0) {
        // left/top edge -> mirror right/bottom detail
        d_r = (int)input[index + stride]
            - floor_div(center + (int)input[index + 2 * stride], 2);
        d_l = d_r;
    } else {
        d_l = (int)input[index - stride]
            - floor_div((int)input[index - 2 * stride] + center, 2);

        if (item == item_count - 1) {
            // right/bottom edge -> mirror left/top detail
            d_r = d_l;
        } else if (item == item_count - 2) {
            // next to right/bottom edge -> mirror center
            d_r = (int)input[index + stride] - center;
        } else {
            d_r = (int)input[index + stride]
                - floor_div(center + (int)input[index + 2 * stride], 2);
        }
    }

    // approximation
    int a = center + floor_div(d_l + d_r + 2, 4);

    // map approximation coefficients to left/top half of output
    output[base + (item / 2) * stride] = a;

    // map detail coefficients to right/bottom half of output
    // right edge (for odd lenghts) has no right detail
    if (item < item_count - 1) {
        output[base + (approx_item_count + (item / 2)) * stride] = d_r;
    }

    //printf("done");
}


/*
// calculate original values from approximation and detail
// width and height must be positive
// axis != 1 -> left to right
// axis == 1 -> top to bottom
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

    size_t line = vertical ? x : y;
    size_t item = 2 * (vertical ? y : x) + 1;

    size_t line_count = vertical ? width : height;
    size_t item_count = vertical ? height : width;

    size_t approx_item_count = (item_count + 1) / 2;

    if (item_count == 0 || line >= line_count) {
        return;
    }

    size_t stride = vertical ? width : 1; // direction of offset/neighbors

    size_t base = vertical ? line : line * width; // line[0]
    size_t offset = item * stride; // every odd pixel of line
    size_t offset_approx = (item / 2) * stride;
    size_t offset_detail = (approx_item_count + (item / 2)) * stride;

    size_t index = base + offset;

    if (item_count == 1) {
        output[base] = input[base];
        return;
    }

    int x_l, x_r;

    if (item == 1) {
        // next to left/top edge -> mirror right/bottom detail
        x_l = (int)input[base + offset_approx] - floor_div(2 * (int)input[base + offset_detail] + 2, 4);
        x_r = (int)input[base + offset_approx + stride] - floor_div((int)input[base + offset_detail] + (int)input[base + offset_detail + stride] + 2, 4);
    } else {
        x_l = (int)input[base + offset_approx] - floor_div((int)input[base + offset_detail - stride] + (int)input[base + offset_detail] + 2, 4);

        if (item == item_count - 1) {
            // right/bottom edge -> mirror left/top value
            x_r = x_l;
        } else if (item == item_count - 2) {
            // next to right/bottom edge -> mirror left/top detail
            x_r = (int)input[base + offset_approx + stride] - floor_div(2 * (int)input[base + offset_detail] + 2, 4);
        } else {
            x_r = (int)input[base + offset_approx + stride] - floor_div((int)input[base + offset_detail] + (int)input[base + offset_detail + stride] + 2, 4);
        }
    }

    output[index - stride] = x_l;

    output[index] = input[base + offset_detail] + floor_div(x_l + x_r, 2);

    if (item == item_count - 2) {
        output[index + stride] = x_r;
    }

    //printf("done");
}*/

inline int reconstruct_even(
    __global const int *input,
    size_t base,
    size_t stride,
    size_t approx_count,
    size_t detail_count,
    size_t k)
{
    int a = input[base + k * stride];

    if (detail_count == 0)
        return a;

    size_t detail_base = base + approx_count * stride;

    // Symmetric boundary extension
    size_t left = (k == 0) ? 0 : k - 1;
    size_t right = (k < detail_count) ? k : detail_count - 1;

    int d_l = input[detail_base + left * stride];
    int d_r = input[detail_base + right * stride];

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

    size_t line = vertical ? x : y;
    size_t k = vertical ? y : x;

    size_t line_count = vertical ? width : height;
    size_t item_count = vertical ? height : width;

    size_t approx_count = (item_count + 1) / 2;
    size_t detail_count = item_count / 2;

    if (line >= line_count || k >= approx_count)
        return;

    size_t stride = vertical ? width : 1;
    size_t base = vertical ? line : line * width;

    size_t item = 2 * k;
    size_t index = base + item * stride;

    // Undo update: reconstruct even sample
    int x_l = reconstruct_even(
        input, base, stride,
        approx_count, detail_count, k
    );

    output[index] = x_l;

    // No corresponding odd sample
    if (k >= detail_count)
        return;

    // Reconstruct the next even sample.
    // Mirror the current sample at the boundary.
    int x_r = x_l;

    if (k + 1 < approx_count) {
        x_r = reconstruct_even(
            input, base, stride,
            approx_count, detail_count, k + 1
        );
    }

    int d = input[base + (approx_count + k) * stride];

    // Undo prediction: reconstruct odd sample
    output[index + stride] = d + floor_div(x_l + x_r, 2);
}
