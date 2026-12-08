// SPDX-License-Identifier: Apache-2.0
// Host-only test: link with either YOLOv8 or YOLO11 postprocess.cc.
#ifdef TEST_YOLO11
#include "yolo11.h"
#else
#include "yolov8.h"
#endif

#include <cmath>
#include <cstdio>

int main()
{
    const int model_size = 640;
    const int output_count = 6;
    rknn_tensor_attr attrs[output_count] = {};
    rknn_output outputs[output_count] = {};
    float box_logits[8] = {};
    float scores[3][OBJ_CLASS_NUM] = {};

    // Each DFL pair decodes to a fractional distance of approximately 0.401.
    const float logit = std::log(0.401f / (1.0f - 0.401f));
    for (int side = 0; side < 4; ++side)
        box_logits[side * 2 + 1] = logit;

    // Three 1x1 branches, with only the first producing a detection.
    scores[0][0] = 0.9f;
    for (int branch = 0; branch < 3; ++branch)
    {
        const int box_index = branch * 2;
        attrs[box_index].dims[1] = 8;
        attrs[box_index].dims[2] = 1;
        attrs[box_index].dims[3] = 1;
        outputs[box_index].buf = box_logits;
        outputs[box_index + 1].buf = scores[branch];
    }

    rknn_app_context_t context = {};
    context.io_num.n_output = output_count;
    context.output_attrs = attrs;
    context.model_width = model_size;
    context.model_height = model_size;

    const float distance = std::exp(logit) / (1.0f + std::exp(logit));
    const float start = (0.5f - distance) * model_size;
    const float end = (0.5f + distance) * model_size;
    const float scales[] = {0.25f, 0.5f, 1.0f, 2.0f};
    const int padding[] = {0, 12};

    for (float scale : scales)
    {
        for (int pad : padding)
        {
            letterbox_t letterbox = {pad, pad, scale};
            object_detect_result_list result = {};
            if (post_process(&context, outputs, &letterbox, BOX_THRESH, NMS_THRESH, &result) != 0 ||
                result.count != 1)
            {
                std::fprintf(stderr, "Expected exactly one detection\n");
                return 1;
            }

            const int expected_start = static_cast<int>((start - pad) / scale);
            const int expected_end = static_cast<int>((end - pad) / scale);
            const image_rect_t &box = result.results[0].box;
            if (box.left != expected_start || box.top != expected_start ||
                box.right != expected_end || box.bottom != expected_end)
            {
                std::fprintf(stderr, "scale=%g pad=%d: got [%d,%d,%d,%d], expected [%d,%d,%d,%d]\n",
                             scale, pad, box.left, box.top, box.right, box.bottom,
                             expected_start, expected_start, expected_end, expected_end);
                return 1;
            }
        }
    }

    std::puts("Box coordinate precision: all 8 cases passed");
    return 0;
}
