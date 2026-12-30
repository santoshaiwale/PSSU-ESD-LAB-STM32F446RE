/*
 * Copyright (c) 2026
 * Author: Santosh Aiwale
 * Company: Smartedgeio systemes
 * Contact: +91 8698697757
 * Website: www.smartedgeio.com
 * Email: info@smartedgeio.com
 */

#ifndef GESTURE_AI_H
#define GESTURE_AI_H

#include <stddef.h>
#include <stdint.h>

#define GESTURE_AI_SAMPLE_COUNT 125U
#define GESTURE_AI_AXIS_COUNT 3U
#define GESTURE_AI_INPUT_SIZE (GESTURE_AI_SAMPLE_COUNT * GESTURE_AI_AXIS_COUNT)
#define GESTURE_AI_CLASS_COUNT 4U

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
    const char *label;
    uint32_t label_index;
    float confidence;
    const char *class_labels[GESTURE_AI_CLASS_COUNT];
    float class_scores[GESTURE_AI_CLASS_COUNT];
} GestureAI_Result;

void GestureAI_Init(void);
int GestureAI_Run(const float *samples, size_t sample_count, GestureAI_Result *result);

#ifdef __cplusplus
}
#endif

#endif
