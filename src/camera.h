#define CAMERA_SPEED 4.0f

static void adjust_camera_magnets(ng_room* self, entity_t* actor);
static ng_point_t* obj_room_position(const entity_t* e, ng_point_t* out_point);
static ng_point_t obj_camera_offset(entity_t* e);
static ng_point_t room_to_screen_opts(ng_point_t pos, uint32_t options);
static void vm_run_with_args2(ng_string_t name, ...);

typedef enum ng_layout_units_t {
    LAYOUT_POINTS = 0x0,
    LAYOUT_PIXELS = 0x1
} ng_layout_units_t;

static void refresh_ui(uint8_t state) {
    // TODO: refresh_ui
    // fprintf(stderr, "TODO: refresh_ui\n");
}

static float mat_mult(const float* a, const float* m2, float* out) {
    const float* b = m2;
    float* c = out;

    // line 0
    c[0]  = b[0]*a[0]  + b[1]*a[4]  + b[2]*a[8]  + b[3]*a[12];
    c[1]  = b[0]*a[1]  + b[1]*a[5]  + b[2]*a[9]  + b[3]*a[13];
    c[2]  = b[0]*a[2]  + b[1]*a[6]  + b[2]*a[10] + b[3]*a[14];
    c[3]  = b[0]*a[3]  + b[1]*a[7]  + b[2]*a[11] + b[3]*a[15];

    // line 1
    c[4]  = b[4]*a[0]  + b[5]*a[4]  + b[6]*a[8]  + b[7]*a[12];
    c[5]  = b[4]*a[1]  + b[5]*a[5]  + b[6]*a[9]  + b[7]*a[13];
    c[6]  = b[4]*a[2]  + b[5]*a[6]  + b[6]*a[10] + b[7]*a[14];
    c[7]  = b[4]*a[3]  + b[5]*a[7]  + b[6]*a[11] + b[7]*a[15];

    // line 2
    c[8]  = b[8]*a[0]  + b[9]*a[4]  + b[10]*a[8]  + b[11]*a[12];
    c[9]  = b[8]*a[1]  + b[9]*a[5]  + b[10]*a[9]  + b[11]*a[13];
    c[10] = b[8]*a[2]  + b[9]*a[6]  + b[10]*a[10] + b[11]*a[14];
    c[11] = b[8]*a[3]  + b[9]*a[7]  + b[10]*a[11] + b[11]*a[15];

    // line 3
    c[12] = b[12]*a[0] + b[13]*a[4] + b[14]*a[8]  + b[15]*a[12];
    c[13] = b[12]*a[1] + b[13]*a[5] + b[14]*a[9]  + b[15]*a[13];
    c[14] = b[12]*a[2] + b[13]*a[6] + b[14]*a[10] + b[15]*a[14];

    float result = a[15] * b[15];
    c[15] = b[12]*a[3] + b[13]*a[7] + b[14]*a[11] + result;

    return result;
}

static ng_point_t* screen_size(ng_point_t* outSize, ng_layout_units_t units) {
    if (!outSize) {
        return NULL;
    }

    if (units == LAYOUT_PIXELS) {
        outSize->x = state->scene.virtual_screen_size.x * state->scene.device_scale;
        outSize->y = state->scene.virtual_screen_size.y * state->scene.device_scale;
    } else {
        outSize->x = state->scene.virtual_screen_size.x;
        outSize->y = state->scene.virtual_screen_size.y;
    }

    return outSize;
}

static float rect_width(ng_rect_t rect) {
    return rect.x2 - rect.x1;
}

static float rect_height(ng_rect_t rect) {
    return rect.y2 - rect.y1;
}

static float clamped_camera_zoom(void) {
    float target_zoom = state->scene.camera_base_zoom * state->scene.camera_zoom_motor.float_value;

    if (target_zoom < 1.0f) {
        ng_point_t screenSize;
        screen_size(&screenSize, LAYOUT_POINTS);

        ng_rect_t bounds = state->scene.room->camera_bounds;

        float room_width  = rect_width(bounds); // temp0_1
        float room_height = rect_height(bounds); // temp0_2

        float ratio_x = screenSize.x / room_width;
        float ratio_y = screenSize.y / room_height;

        float min_required_zoom_x = NG_MIN(ratio_x, 1.0f);
        float min_required_zoom_y = NG_MIN(ratio_y, 1.0f);

        float min_zoom_limit = NG_MAX(min_required_zoom_x, min_required_zoom_y);
        target_zoom = NG_MAX(target_zoom, min_zoom_limit);
    }

    return target_zoom;
}

static ng_point_t* clamp_camera(ng_point_t* outPoint, ng_point_t pos) {
    if (!outPoint) {
        return NULL;
    }

    if (!state->scene.room) {
        outPoint->x = 0.0f;
        outPoint->y = 0.0f;
        return outPoint;
    }

    ng_rect_t bounds = state->scene.room->camera_bounds;

    ng_point_t screenSize;
    screen_size(&screenSize, LAYOUT_POINTS);

    float zoom = clamped_camera_zoom();
    float inv_zoom = 1.0f / zoom;

    // Half-dimensions adjusted according to the zoom
    float half_view_width  = (screenSize.x * 0.5f) * inv_zoom;
    float half_view_height = (screenSize.y * 0.5f) * inv_zoom;

    // 4. Calculate the allowed bounds for the camera center
    float min_cam_x = bounds.x1 + half_view_width;
    float max_cam_x = bounds.x2 - half_view_width;

    float min_cam_y = bounds.y1 + half_view_height;
    float max_cam_y = bounds.y2 - half_view_height;

    // 5. Clamp the X axis
    if (max_cam_x < min_cam_x) {
        // The room is smaller than the screen: center the camera on the X axis
        outPoint->x = (bounds.x1 + bounds.x2) * 0.5f; // center on X axis
    } else {
        // Standard clamping: clamp(pos.x, min_cam_x, max_cam_x)
        if (pos.x < min_cam_x) {
            outPoint->x = min_cam_x;
        } else if (pos.x > max_cam_x) {
            outPoint->x = max_cam_x;
        } else {
            outPoint->x = pos.x;
        }
    }

    if (max_cam_y < min_cam_y) {
        // The room is smaller than the screen: center the camera on the Y axis
        outPoint->y = (bounds.y1 + bounds.y2) * 0.5f; // center on Y axis
    } else {
        // Standard clamping: clamp(pos.y, min_cam_y, max_cam_y)
        if (pos.y < min_cam_y) {
            outPoint->y = min_cam_y;
        } else if (pos.y > max_cam_y) {
            outPoint->y = max_cam_y;
        } else {
            outPoint->y = pos.y;
        }
    }

    return outPoint;
}

static ng_point_t clamped_camera_translation(ng_point_t* outPoint, uint32_t options) {
    if (!outPoint) {
        return (ng_point_t){0, 0};
    }

    // 1. Start with the base camera position
    float targetX = state->scene.camera_position.x;
    float targetY = state->scene.camera_position.y;

    // 2. Add the base camera off   set (standard offset)
    targetX += state->scene.camera_offset_value.x;
    targetY += state->scene.camera_offset_value.y;

    // 3. Option 0x10: Add the rotation-related offset if the flag is active
    if (options & 0x10) {
        targetX += state->scene.camera_rotate_offset_value.x;
        targetY += state->scene.camera_rotate_offset_value.y;
    }

    // 4. Clamp the obtained position to stay within the allowed limits
    // (Adjust targetX/targetY to the room/scene boundaries)
    ng_point_t inputPos = { targetX, targetY };
    clamp_camera(outPoint, inputPos);

    return *outPoint;
}

static float* camera_matrix(float* outMatrix, int32_t options) {
    ng_point_t scr_size;
    screen_size(&scr_size, LAYOUT_POINTS);
    
    float center_x = scr_size.x * 0.5f;
    float center_y = scr_size.y * 0.5f;

    // Option 0x40 : Add the "camera shake" to the center
    if (options & 0x40) {
        center_x += state->scene.camera_shake_offset.x;
        center_y += state->scene.camera_shake_offset.y;
    }

    // 2. Calculate the global scale (camera zoom * room scale)
    float zoom = clamped_camera_zoom();
    if (state->scene.room) {
        zoom *= state->scene.room->room_scale;
    }

    //  Safety against division by zero or zero/negative zoom
    if (zoom < 1.1920929e-07f) {
        zoom = 1.0f;
    }

    // 3. Base transformation matrix (Scale + Center translation)
    // This is a 4x4 matrix (equivalent to a 'zoom' scale positioned at (centerX, centerY))
    float current_matrix[16] = {
        zoom,  0.0f,  0.0f,  0.0f,
        0.0f,  zoom,  0.0f,  0.0f,
        0.0f,  0.0f,  1.0f,  0.0f,
     center_x, center_y, 0.0f, 1.0f
    };

    // Option 0x10 : Apply rotation
    if (options & 0x10) {
        // Convert the angle from degrees to radians (0.0174532924f ≈ π / 180)
        float rad = state->scene.camera_rotate_angle_value * 0.0174532924f;
        float cosA = cosf(rad);
        float sinA = sinf(rad);

        // 2D rotation matrix around the Z axis
        float rot_matrix[16] = {
             cosA,  sinA, 0.0f, 0.0f,
            -sinA,  cosA, 0.0f, 0.0f,
             0.0f,  0.0f, 1.0f, 0.0f,
             0.0f,  0.0f, 0.0f, 1.0f
        };

        // Multiply the current matrix by the rotation matrix
        float tempMatrix[16];
        mat_mult(current_matrix, rot_matrix, &tempMatrix);
        for (int i = 0; i < 16; i++) current_matrix[i] = tempMatrix[i];
    }

    // Option 0x20 : Apply the camera offset (translation)
    if (options & 0x20) {
        ng_point_t camTrans;
        clamped_camera_translation(&camTrans, options);

        // Negative translation matrix (-camTrans.x, -camTrans.y)
        float trans_matrix[16] = {
              1.0f,        0.0f,      0.0f, 0.0f,
              0.0f,        1.0f,      0.0f, 0.0f,
              0.0f,        0.0f,      1.0f, 0.0f,
            -camTrans.x, -camTrans.y, 0.0f, 1.0f
        };

        // Multiply by the translation matrix
        float tempMatrix[16];
        mat_mult(current_matrix, trans_matrix, tempMatrix);
        for (int i = 0; i < 16; i++) current_matrix[i] = tempMatrix[i];
    }

    // 4. Copy the result into the return pointer
    if (outMatrix) {
        memcpy(outMatrix, current_matrix, sizeof(float) * 16);
    }

    return outMatrix;
}

static void camera_update(float delta) {
    if (state->scene.camera_detached)
        return;

    // update camera motors (zoom, move, rotate, offset)
    ng_motor_update(&state->scene.camera_zoom_motor, delta);
    ng_motor_update(&state->scene.camera_move_motor, delta);
    ng_motor_update(&state->scene.camera_rotate_motor, delta);
    ng_motor_update(&state->scene.camera_offset_motor, delta);

    if (state->scene.camera_paused)
        return;

    ng_point_t old_pos = state->scene.camera_position;

    // follow the entity (Actor) if defined
    if (state->scene.camera_following_actor) {
        if (state->scene.room) {
            adjust_camera_magnets(state->scene.room, state->scene.camera_following_actor);
        }

        // Zoom management (instant or progressive)
        if (delta == 0.0f || state->scene.snap_camera) {
            state->scene.camera_base_zoom = state->scene.camera_base_zoom_dest;
        } else {
            float target_zoom = state->scene.camera_base_zoom_dest;
            float current_zoom = state->scene.camera_base_zoom;

            if (target_zoom != current_zoom) {
                float zoom_step = delta * state->scene.camera_zoom_speed;
                if (target_zoom <= current_zoom) {
                    current_zoom -= zoom_step;
                    if (current_zoom < target_zoom)
                        current_zoom = target_zoom;
                } else {
                    current_zoom += zoom_step;
                    if (current_zoom > target_zoom)
                        current_zoom = target_zoom;
                }
                state->scene.camera_base_zoom = current_zoom;
            }
        }

        // Compute the target camera position based on the actor's position
        ng_point_t room_pos;
        obj_room_position(state->scene.camera_following_actor, &room_pos);
        ng_point_t offset = obj_camera_offset(state->scene.camera_following_actor);

        ng_point_t target_pos;
        target_pos.x = room_pos.x + offset.x + state->scene.camera_follow_offset.x;
        target_pos.y = room_pos.y + offset.y + state->scene.camera_follow_offset.y;

        // restrict the camera position to stay within the room boundaries
        clamp_camera(&state->scene.camera_pos_dest, target_pos);
    }

    // apply instant camera movement if requested
    if (state->scene.snap_camera) {
        state->scene.camera_position = state->scene.camera_pos_dest;
        state->scene.camera_base_zoom = state->scene.camera_base_zoom_dest;
        refresh_ui(0);
    }

    // Smooth interpolation factor based on delta time and CAMERA_SPEED
    // TODO: settings.CAMERA_SPEED
    float t = exp2f(-CAMERA_SPEED * delta);
    
    if (t > 0.0f) {
        if (t < 1.0f) {
            state->scene.camera_position.y = state->scene.camera_position.y * t + state->scene.camera_pos_dest.y * (1.0f - t);
            state->scene.camera_position.x = state->scene.camera_position.x * t + state->scene.camera_pos_dest.x * (1.0f - t);
        }
    } else {
        state->scene.camera_position = state->scene.camera_pos_dest;
    }

    // check if the camera has moved significantly to trigger DinkyVM scripts
    float dx = state->scene.camera_position.x - old_pos.x;
    float dy = state->scene.camera_position.y - old_pos.y;
    float dist_sq = dx * dx + dy * dy;
    float dist = sqrtf(dist_sq);

    if (dist > 1.0f) {
        // TODO: if a specific input mode is active (bitfield)
        // if (!((state->input_mode >> 23) & 1)) {
        //     self->vtable_57(self, state->cursor.pos.x, 0x200);
        // } else 
        {
            ng_point_t screen_pos = room_to_screen_opts(state->cursor.pos, 0x31);
            vm_run_with_args2(NG_STRING("_receiveCameraMoved"), state->vm.vm->root_table, ng_point(screen_pos.x, screen_pos.y), 0);
        }
    }

    // Shake effect based on trauma value, which decreases over time
    float trauma = state->scene.camera_trama;
    if (trauma <= 0.0f)
        return;

    if (trauma <= 0.1f)
    {
        // Reset camera shake parameters to zero when trauma is very low
        state->scene.camera_trama = 0.0f;
        state->scene.camera_shake_offset.x = 0.0f;
        state->scene.camera_shake_offset.y = 0.0f;
        state->scene.camera_shake_angle = 0.0f;
        return;
    }

    // LCG parameters: multiplier = 0x343fd, increment = 0x269ec3
    state->rand_seed = state->rand_seed * 0x343fd + 0x269ec3;
    float rand1 = (float)((int32_t)(((state->rand_seed >> 16 & 0x7fff) << 16) + ((state->rand_seed * 0x343fd + 0x269ec3) >> 16))) * 4.65661287e-10f;
    state->scene.camera_shake_offset.x = (rand1 * 2.0f - 1.0f) * (trauma * 2.0f);

    state->rand_seed = (state->rand_seed * 0x343fd) * 0x343fd + 0x1e278e7a;
    float rand2 = (float)((int32_t)((((state->rand_seed + 0x269ec3) >> 16 & 0x7fff) << 16) + ((state->rand_seed * 0x343fd + 0x1e278e7a) >> 16))) * 4.65661287e-10f;
    state->scene.camera_shake_offset.y = (rand2 * 2.0f - 1.0f) * (trauma * 2.0f);

    state->rand_seed = (state->rand_seed * 0x343fd) * 0x343fd + 0x1e278e7a;
    float rand3 = (float)((int32_t)((((state->rand_seed + 0x269ec3) >> 16 & 0x7fff) << 16) + ((state->rand_seed * 0x343fd + 0x1e278e7a) >> 16))) * 4.65661287e-10f;

    // The trauma value decreases over time based on the camera_trama_decay factor.
    state->scene.camera_trama -= delta * state->scene.camera_trama_decay;
    state->scene.camera_shake_angle = (rand3 * 2.0f - 1.0f) * (trauma * 0.25f);
}

static void camera_position(ng_point_t pos) {
    ng_point_t clamped_pos;
    clamp_camera(&clamped_pos, pos);
    state->scene.camera_position = clamped_pos;
}

static void camera_at(ng_point_t pos) {
    state->scene.camera_following_actor = 0;
    camera_position(pos);
    state->scene.camera_pos_dest = state->scene.camera_position;
}

static void camera_shake(float trama, float decay) {
    // Initialize the trauma to zero and reset the shake parameters
    if (trama < 0.0f) {
        state->scene.camera_shake_offset = (ng_point_t){ 0.0f, 0.0f };
        state->scene.camera_shake_angle = 0.0f;
        state->scene.camera_trama = 0.0f;
        return;
    }

    float decayRate = decay;

    // if the trauma is zero, set the decay rate to a default value of 4.0 seconds
    if (trama == 0.0f) {
        decayRate = 4.0f;
    }

    // use the global setting to scale the trauma value, allowing users to reduce or disable screen shake effects.
    trama *= 1.5f; // TODO: settings.CAMERA_SHAKE;

    float currentTrama = state->scene.camera_trama;

    // if the current trauma is greater than the new trauma, halve the new trauma value
    // this prevents excessive accumulation during chain explosions
    if (currentTrama > trama) {
        trama *= 0.5f;
    }

    // The trauma value is accumulated and clamped between 0.0f and 20.0f to prevent excessive shaking.
    float newTrama = currentTrama + trama;
    newTrama = NG_CLAMP(newTrama, 0.0f, 20.0f);

    // record the new shake constants
    state->scene.camera_trama_decay = decayRate;
    state->scene.camera_trama = newTrama;
}
