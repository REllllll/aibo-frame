/*
 * animation.c - Animation System Implementation
 */

#include <math.h>
#include <string.h>
#include "animation.h"

#define PI 3.14159265f

/* Internal helper functions */
static float easing_linear(float t);
static float easing_ease_in(float t);
static float easing_ease_out(float t);
static float easing_ease_in_out(float t);
static float easing_bounce(float t);
static uint16_t get_next_anim_id(anim_manager_t *manager);

void animation_init(anim_manager_t *manager)
{
    if (manager == NULL) {
        return;
    }

    memset(manager, 0, sizeof(anim_manager_t));
    manager->count = 0;
    manager->current_time_ms = 0;
}

int16_t animation_play(anim_manager_t *manager, const animation_t *anim)
{
    if (manager == NULL || anim == NULL) {
        return -1;
    }

    /* Find empty slot */
    int8_t slot = -1;
    for (uint8_t i = 0; i < ANIM_MAX_ANIMATIONS; i++) {
        if (manager->animations[i].state == ANIM_STATE_IDLE) {
            slot = i;
            break;
        }
    }

    if (slot < 0) {
        return -1;  /* No available slots */
    }

    /* Copy animation configuration */
    memcpy(&manager->animations[slot], anim, sizeof(animation_t));

    /* Assign unique ID */
    manager->animations[slot].id = get_next_anim_id(manager);

    /* Initialize runtime state */
    manager->animations[slot].state = ANIM_STATE_PLAYING;
    manager->animations[slot].start_time_ms = manager->current_time_ms;
    manager->animations[slot].current_time_ms = manager->current_time_ms;

    manager->count++;

    return manager->animations[slot].id;
}

void animation_stop(anim_manager_t *manager, uint16_t anim_id)
{
    if (manager == NULL) {
        return;
    }

    for (uint8_t i = 0; i < ANIM_MAX_ANIMATIONS; i++) {
        if (manager->animations[i].id == anim_id &&
            manager->animations[i].state != ANIM_STATE_IDLE) {
            manager->animations[i].state = ANIM_STATE_IDLE;
            manager->count--;
            break;
        }
    }
}

void animation_update(anim_manager_t *manager, uint32_t current_time_ms)
{
    if (manager == NULL) {
        return;
    }

    manager->current_time_ms = current_time_ms;

    for (uint8_t i = 0; i < ANIM_MAX_ANIMATIONS; i++) {
        animation_t *anim = &manager->animations[i];

        if (anim->state != ANIM_STATE_PLAYING) {
            continue;
        }

        anim->current_time_ms = current_time_ms;

        /* Check if animation is complete */
        uint32_t elapsed = current_time_ms - anim->start_time_ms;
        if (elapsed >= anim->duration_ms) {
            anim->state = ANIM_STATE_COMPLETED;
            manager->count--;

            /* Handle chained animations */
            if (anim->trigger == TRIGGER_CHAIN && anim->chain_anim_id > 0) {
                /* Chain trigger would start another animation here */
            }
        }
    }
}

float easing_calc(easing_type_t easing, float progress)
{
    /* Clamp progress to 0.0 - 1.0 */
    if (progress <= 0.0f) {
        return 0.0f;
    }
    if (progress >= 1.0f) {
        return 1.0f;
    }

    switch (easing) {
        case EASING_LINEAR:
            return easing_linear(progress);
        case EASING_EASE_IN:
            return easing_ease_in(progress);
        case EASING_EASE_OUT:
            return easing_ease_out(progress);
        case EASING_EASE_IN_OUT:
            return easing_ease_in_out(progress);
        case EASING_BOUNCE:
            return easing_bounce(progress);
        default:
            return easing_linear(progress);
    }
}

animation_t *animation_get(anim_manager_t *manager, uint16_t anim_id)
{
    if (manager == NULL) {
        return NULL;
    }

    for (uint8_t i = 0; i < ANIM_MAX_ANIMATIONS; i++) {
        if (manager->animations[i].id == anim_id &&
            manager->animations[i].state != ANIM_STATE_IDLE) {
            return &manager->animations[i];
        }
    }

    return NULL;
}

bool animation_is_complete(const animation_t *anim)
{
    if (anim == NULL) {
        return false;
    }
    return anim->state == ANIM_STATE_COMPLETED;
}

/* ==================== Easing Functions ==================== */

static float easing_linear(float t)
{
    return t;
}

static float easing_ease_in(float t)
{
    return t * t;
}

static float easing_ease_out(float t)
{
    return 1.0f - (1.0f - t) * (1.0f - t);
}

static float easing_ease_in_out(float t)
{
    if (t < 0.5f) {
        return 2.0f * t * t;
    } else {
        float f = 2.0f * t - 1.0f;
        return 1.0f - 0.5f * f * f;
    }
}

static float easing_bounce(float t)
{
    /* Simple bounce approximation */
    if (t < (1.0f / 2.75f)) {
        return 7.5625f * t * t;
    } else if (t < (2.0f / 2.75f)) {
        float f = t - (1.5f / 2.75f);
        return 7.5625f * f * f + 0.75f;
    } else if (t < (2.5f / 2.75f)) {
        float f = t - (2.25f / 2.75f);
        return 7.5625f * f * f + 0.9375f;
    } else {
        float f = t - (2.625f / 2.75f);
        return 7.5625f * f * f + 0.984375f;
    }
}

/* ==================== Internal Helpers ==================== */

static uint16_t get_next_anim_id(anim_manager_t *manager)
{
    static uint16_t next_id = 1;

    /* Ensure ID is unique */
    uint16_t id = next_id++;
    if (next_id == 0) {
        next_id = 1;  /* Wrap around, skip 0 */
    }

    /* Check for collision (unlikely with uint16_t) */
    for (uint8_t i = 0; i < ANIM_MAX_ANIMATIONS; i++) {
        if (manager->animations[i].state != ANIM_STATE_IDLE &&
            manager->animations[i].id == id) {
            /* Collision, get next */
            return get_next_anim_id(manager);
        }
    }

    return id;
}
