/*
 * Copyright (c) 2026
 * Author: Santosh Aiwale
 * Company: Smartedgeio systemes
 * Contact: +91 8698697757
 * Website: www.smartedgeio.com
 * Email: info@smartedgeio.com
 */

#include "gesture_ai.h"
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"

#include <cstring>

static const float *input_samples = nullptr;

static int GetSignalData(size_t offset, size_t length, float *output)
{
    if (input_samples == nullptr || output == nullptr ||
        offset > GESTURE_AI_INPUT_SIZE ||
        length > GESTURE_AI_INPUT_SIZE - offset)
    {
        return -1;
    }

    std::memcpy(output, input_samples + offset, length * sizeof(float));
    return EIDSP_OK;
}

static_assert(GESTURE_AI_INPUT_SIZE == EI_CLASSIFIER_DSP_INPUT_FRAME_SIZE,
              "Gesture input dimensions must match the Edge Impulse model");
static_assert(GESTURE_AI_CLASS_COUNT == EI_CLASSIFIER_LABEL_COUNT,
              "Gesture class count must match the Edge Impulse model");

extern "C" void GestureAI_Init(void)
{
    run_classifier_init();
}

extern "C" int GestureAI_Run(const float *samples,
                              size_t sample_count,
                              GestureAI_Result *result)
{
    if (samples == nullptr || result == nullptr ||
        sample_count != GESTURE_AI_INPUT_SIZE)
    {
        return -1;
    }

    *result = {};
    input_samples = samples;

    signal_t signal = {};
    signal.total_length = sample_count;
    signal.get_data = GetSignalData;

    ei_impulse_result_t inference_result = {};
    EI_IMPULSE_ERROR status = run_classifier(&signal, &inference_result, false);
    input_samples = nullptr;

    if (status != EI_IMPULSE_OK)
    {
        return static_cast<int>(status);
    }

    for (uint32_t index = 0U; index < GESTURE_AI_CLASS_COUNT; index++)
    {
        const float score = inference_result.classification[index].value;
        result->class_labels[index] = inference_result.classification[index].label;
        result->class_scores[index] = score;

        if (index == 0U || score > result->confidence)
        {
            result->label_index = index;
            result->label = inference_result.classification[index].label;
            result->confidence = score;
        }
    }

    return 0;
}
