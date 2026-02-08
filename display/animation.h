/*
 * animation.h - Animation System Header
 * Provides animation types, easing functions, and animation control
 */

#ifndef ANIMATION_H
#define ANIMATION_H

#include <stdint.h>
#include <stdbool.h>
#include "canvas.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Maximum number of concurrent animations */
#define ANIM_MAX_ANIMATIONS 8

/* Animation types */
typedef enum {
    ANIM_FADE,          /* Fade in/out animation */
    ANIM_SLIDE,         /* Slide movement animation */
    ANIM_TYPEWRITER,    /* Typewriter text effect */
    ANIM_COUNT,         /* Counting number animation */
    ANIM_BAR,           /* Progress bar animation */
    ANIM_FRAME,         /* Frame-by-frame sprite animation */
    ANIM_TYPE_MAX
} animation_type_t;

/* Easing function types */
typedef enum {
    EASING_LINEAR,          /* Linear interpolation */
    EASING_EASE_IN,         /* Ease in (accelerate) */
    EASING_EASE_OUT,        /* Ease out (decelerate) */
    EASING_EASE_IN_OUT,     /* Ease in and out */
    EASING_BOUNCE,          /* Bounce effect */
    EASING_TYPE_MAX
} easing_type_t;

/* Animation trigger types */
typedef enum {
    TRIGGER_ON_LOAD,    /* Trigger when canvas loads */
    TRIGGER_ON_EVENT,   /* Trigger on specific event */
    TRIGGER_CHAIN       /* Trigger after another animation completes */
} trigger_type_t;

/* Animation states */
typedef enum {
    ANIM_STATE_IDLE,
    ANIM_STATE_PLAYING,
    ANIM_STATE_PAUSED,
    ANIM_STATE_COMPLETED
} anim_state_t;

/* Animation direction for slide */
typedef enum {
    SLIDE_LEFT,
    SLIDE_RIGHT,
    SLIDE_UP,
    SLIDE_DOWN
} slide_dir_t;

/* Animation parameters union */
typedef union {
    struct {
        uint8_t start_opacity;
        uint8_t end_opacity;
    } fade;
    struct {
        slide_dir_t direction;
        int16_t distance;
    } slide;
    struct {
        uint16_t char_delay_ms;
    } typewriter;
    struct {
        int32_t start_value;
        int32_t end_value;
    } count;
    struct {
        uint8_t orientation;    /* 0=horizontal, 1=vertical */
    } bar;
    struct {
        uint16_t start_frame;
        uint16_t end_frame;
        uint16_t frame_delay_ms;
    } frame;
} anim_params_t;

/* Animation structure */
typedef struct {
    uint16_t id;                    /* Animation ID */
    animation_type_t type;          /* Animation type */
    uint16_t target_element;        /* Target element ID */
    uint32_t duration_ms;           /* Animation duration in ms */
    easing_type_t easing;           /* Easing function */
    trigger_type_t trigger;         /* Trigger type */
    anim_params_t params;           /* Type-specific parameters */

    /* Runtime state */
    anim_state_t state;
    uint32_t start_time_ms;
    uint32_t current_time_ms;
    uint16_t chain_anim_id;         /* ID of animation to chain after */
    void *user_data;                /* Optional user data */
} animation_t;

/* Animation manager structure */
typedef struct {
    animation_t animations[ANIM_MAX_ANIMATIONS];
    uint8_t count;
    uint32_t current_time_ms;
} anim_manager_t;

/**
 * @brief Initialize the animation system
 *
 * @param manager Pointer to animation manager
 */
void animation_init(anim_manager_t *manager);

/**
 * @brief Play an animation
 *
 * @param manager Pointer to animation manager
 * @param anim Pointer to animation to play
 * @return int16_t Animation instance ID, -1 on error
 */
int16_t animation_play(anim_manager_t *manager, const animation_t *anim);

/**
 * @brief Stop an animation
 *
 * @param manager Pointer to animation manager
 * @param anim_id Animation ID to stop
 */
void animation_stop(anim_manager_t *manager, uint16_t anim_id);

/**
 * @brief Update all animations (call in main loop)
 *
 * @param manager Pointer to animation manager
 * @param current_time_ms Current system time in milliseconds
 */
void animation_update(anim_manager_t *manager, uint32_t current_time_ms);

/**
 * @brief Calculate easing value
 *
 * @param easing Easing function type
 * @param progress Progress value (0.0 to 1.0)
 * @return float Eased value (0.0 to 1.0)
 */
float easing_calc(easing_type_t easing, float progress);

/**
 * @brief Get animation by ID
 *
 * @param manager Pointer to animation manager
 * @param anim_id Animation ID
 * @return animation_t* Pointer to animation, NULL if not found
 */
animation_t *animation_get(anim_manager_t *manager, uint16_t anim_id);

/**
 * @brief Check if animation is complete
 *
 * @param anim Pointer to animation
 * @return true if animation is completed
 */
bool animation_is_complete(const animation_t *anim);

#ifdef __cplusplus
}
#endif

#endif /* ANIMATION_H */
