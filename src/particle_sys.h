static void ps_load_curve(particle_curve_t* curve, ng_dictionary_t* j_curve) {
    curve->type = ng_dict_int_or(j_curve, NG_STRING("type"), 0);
    curve->start_value1 = ng_dict_float_or(j_curve, NG_STRING("value1"), 0.0f);
    curve->start_value2 = ng_dict_float_or(j_curve, NG_STRING("value2"), 0.0f);
    curve->curve_min = ng_dict_float_or(j_curve, NG_STRING("curveMin"), 0.0f);
    curve->curve_max = ng_dict_float_or(j_curve, NG_STRING("curveMax"), 1.0f);
    curve->has_curve = ng_dict_int_or(j_curve, NG_STRING("hasCurve"), 0);

    ng_array_t *curve1 = ng_dict_arr(j_curve, NG_STRING("curve1"));
    if (curve1) {
        curve->count1 = ng_arr_count(curve1);
        for (uint32_t i = 0; i < curve->count1 && i < MAX_CURVE_POINTS; i++) {
            ng_value_t v = ng_arr_v(curve1, i);
            if (v.type == NGPoint) {
                curve->curve1[i] = v.value.point;
            }
        }
    }

    ng_array_t *curve2 = ng_dict_arr(j_curve, NG_STRING("curve2"));
    if (curve2) {
        curve->count2 = ng_arr_count(curve2);
        for (uint32_t i = 0; i < curve->count2 && i < MAX_CURVE_POINTS; i++) {
            ng_value_t v = ng_arr_v(curve2, i);
            if (v.type == NGPoint) {
                curve->curve2[i] = v.value.point;
            }
        }
    }
}

static emitter_template_t* ps_new_emitter_template(arena_t* arena, ng_dictionary_t* j_emitter) {
    emitter_template_t* e = ARENA_ALLOC(arena, emitter_template_t);
    e->name = ng_dict_str(j_emitter, NG_STRING("name"));
    e->particle_type = ng_dict_int_or(j_emitter, NG_STRING("particleType"), 0);
    e->emitter_type = ng_dict_int_or(j_emitter, NG_STRING("emitterType"), 0);
    e->mipmapped = ng_dict_int_or(j_emitter, NG_STRING("mipmapped"), true);
    e->burst = ng_dict_int_or(j_emitter, NG_STRING("burst"), false);

    ng_rect_t line_rect = ng_dict_rect_or(j_emitter, NG_STRING("linePosition"), (ng_rect_t){0.0f, 0.0f, 0.0f, 0.0f});
    // TODO:
    // e->line_position.p1 = line_rect.p1;
    // e->line_position.p2 = line_rect.p2;

    e->max_particles = ng_dict_int_or(j_emitter, NG_STRING("maxParticles"), 0);
    e->min_emission_factor = ng_dict_float_or(j_emitter, NG_STRING("minEmissionFactor"), 1.0f);
    e->max_emission_factor = ng_dict_float_or(j_emitter, NG_STRING("maxEmissionFactor"), 1.0f);
    e->duration = ng_dict_float_or(j_emitter, NG_STRING("duration"), 0.0f);
    e->render_group = ng_dict_int_or(j_emitter, NG_STRING("renderGroup"), 0);

    e->position.x = ng_dict_float_or(j_emitter, NG_STRING("sourcePositionx"), 0.0f);
    e->position.y = ng_dict_float_or(j_emitter, NG_STRING("sourcePositiony"), 0.0f);

    e->position_variance.x = ng_dict_float_or(j_emitter, NG_STRING("sourcePositionVariancex"), 0.0f);
    e->position_variance.y = ng_dict_float_or(j_emitter, NG_STRING("sourcePositionVariancey"), 0.0f);

    if (ng_dict_has_key(j_emitter, NG_STRING("particleLifespanVariance"))) {
        float lifespan = ng_dict_float_or(j_emitter, NG_STRING("particleLifespan"), 0.0f);
        float variance = ng_dict_float_or(j_emitter, NG_STRING("particleLifespanVariance"), 0.0f);

        e->particle_lifespan.x = lifespan - variance;
        e->particle_lifespan.y = lifespan + variance;
    } else {
        ng_point_t default_point = { 0.0f, 0.0f };
        e->particle_lifespan = ng_dict_point_or(j_emitter, NG_STRING("particleLifespan"), default_point);
    }

    // Forces
    ng_point_t zero_point = { 0.0f, 0.0f };
    e->gravity = ng_dict_point_or(j_emitter, NG_STRING("gravity"), zero_point);
    e->wind_factor = ng_dict_point_or(j_emitter, NG_STRING("windFactor"), zero_point);

    // Colors
    color_t default_color = { 1.0f, 1.0f, 1.0f, 1.0f };
    e->start_color1 = ng_dict_color_or(j_emitter, NG_STRING("startColor1"), default_color);
    e->start_color2 = ng_dict_color_or(j_emitter, NG_STRING("startColor2"), default_color);
    e->end_color1 = ng_dict_color_or(j_emitter, NG_STRING("endColor1"), default_color);
    e->end_color2 = ng_dict_color_or(j_emitter, NG_STRING("endColor2"), default_color);

    e->has_end_color = (uint8_t)ng_dict_int_or(j_emitter, NG_STRING("hasEndColor"), 0);

    // Overwrite alphas to 1.0f
    e->start_color1.a = 1.0f;
    e->start_color2.a = 1.0f;
    e->end_color1.a = 1.0f;
    e->end_color2.a = 1.0f;

    // Angles & Curves
    e->absolute_angle = ng_dict_int_or(j_emitter, NG_STRING("absoluteAngle"), false);
    float rotate_to_dir = ng_dict_float_or(j_emitter, NG_STRING("rotateToDirection"), 0.0f);
    e->rotate_to_direction = (rotate_to_dir != 0.0f);

    ps_load_curve(&e->rotation_curve, ng_dict_dict(j_emitter, NG_STRING("rotationCurve")));
    ps_load_curve(&e->angle_curve, ng_dict_dict(j_emitter, NG_STRING("angleCurve")));
    ps_load_curve(&e->speed_curve, ng_dict_dict(j_emitter, NG_STRING("speedCurve")));
    ps_load_curve(&e->alpha_curve, ng_dict_dict(j_emitter, NG_STRING("alphaCurve")));
    ps_load_curve(&e->color_curve, ng_dict_dict(j_emitter, NG_STRING("colorCurve")));
    ps_load_curve(&e->gravity_curve, ng_dict_dict(j_emitter, NG_STRING("gravityCurve")));
    ps_load_curve(&e->wind_factor_curve, ng_dict_dict(j_emitter, NG_STRING("windFactorCurve")));

    // Size curves
    e->size_split_axis = ng_dict_int_or(j_emitter, NG_STRING("sizeSplitAxis"), false);
    if (!ng_dict_has_key(j_emitter, NG_STRING("sizeCurve"))) {
        ps_load_curve(&e->size_x_curve, ng_dict_dict(j_emitter, NG_STRING("sizeXCurve")));
        ps_load_curve(&e->size_y_curve, ng_dict_dict(j_emitter, NG_STRING("sizeYCurve")));
    } else {
        ps_load_curve(&e->size_x_curve, ng_dict_dict(j_emitter, NG_STRING("sizeCurve")));
    }

    // Texture handling
    e->texture_name = ng_dict_str(j_emitter, NG_STRING("textureFilename"));
    ng_string_t texture_data_str = ng_dict_str(j_emitter, NG_STRING("textureData"));

    if (e->texture_name.size > 0) {
        // Ensure .png extension
        if (!str_ends_with(e->texture_name, NG_STRING(".png"))) {
            e->texture_name = str_append(arena, e->texture_name, NG_STRING(".png"));
        }

        // TODO:
        //GGGraphicsTexture::Options options;
        //options.generateMipmaps = !e->mipmapped;

        ng_pack_data data = ng_packs_read(e->texture_name);
        if(data.size) {
            ng_load_png_data(data, e->texture_name, e->texture);
        } else {
            ng_string_t texture_name = str_substr(e->texture_name, 0, e->texture_name.size - 4);
            texture_name = str_append(arena, texture_name, NG_STRING(".ktxbz"));
            ng_pack_data data = ng_packs_read(texture_name);
            ng_load_ktx_data(data, texture_name, e->texture);
        }
    } else if (texture_data_str.size) {
        fprintf(stderr, "Particle has embedded texture data, but e is not yet supported in e implementation.");
        // Load embedded base85 texture data
        // GGData* data = GGData::create();
        // data->initWithBase85String(textureDataStr->c_str(), false);
        // e->texture_data = GGRetain(data->autoRelease());

        // GGTexture2D* newTex = new GGTexture2D();
        // e->texture = newTex;

        // GGGraphicsTexture::Options options;
        // GGString* generatedName = GGString::stringWithFormat("Particle-%p.png", e);
        // newTex->createImageWithData(e->texture_data, generatedName, scale, &options);
    }

    // Texture Animation details
    e->texture_animation_type = ng_dict_int_or(j_emitter, NG_STRING("textureAnimationType"), 0);
    e->texture_frame_width = ng_dict_int_or(j_emitter, NG_STRING("textureFrameWidth"), 1);
    e->texture_frame_height = ng_dict_int_or(j_emitter, NG_STRING("textureFrameHeight"), 1);
    e->texture_frame_rate = ng_dict_int_or(j_emitter, NG_STRING("textureFrameRate"), 30);

    ng_point_t default_anchor = { 0.0f, 0.0f };
    e->texture_frame_anchor = ng_dict_point_or(j_emitter, NG_STRING("textureFrameAnchor"), default_anchor);
    e->texture_frame_anchor_type = ng_dict_int_or(j_emitter, NG_STRING("textureFrameAnchorType"), 0);

    // Custom shader
    // e->shader_descriptor = GGRetain(ng_dict_object(j_emitter, "shader", nullptr));
    return e;
}

static emitter_template_t** ps_load_templates_dict(ng_dictionary_t* j_templates) {
    ng_array_t *j_emitters = ng_dict_arr(j_templates, NG_STRING("emitters"));
    uint32_t emitter_count = ng_arr_count(j_emitters);
    emitter_template_t** templates = ARENA_ALLOC_ARRAY(state->vm.vm->arena, emitter_template_t*, emitter_count);
    for (uint32_t i = 0; i < emitter_count; i++) {
        ng_value_t emitter_v = ng_arr_v(j_emitters, i);
        emitter_template_t* template = ps_new_emitter_template(state->arena, ng_dict(emitter_v));
        templates[i] = template;
    }
    return templates;
}

static emitter_template_t** ps_load_templates(ng_string_t name) {
    ng_dictionary_t* j_templates = ng_dict(ng_packs_read_dict(name));
    return ps_load_templates_dict(j_templates);
}

static void particle_emitter_setup_arrays(particle_emitter_t* e) {
    NG_ASSERT(e->particle_count < MAX_PARTICLES);
    e->particle_count = e->max_particles;
    e->emit_counter = 0.0f;
    e->active = true;
    
    emitter_template_t* tmpl = e->emitter_template;
    ng_point_t texture_size = (ng_point_t){ 0.0f, 0.0f };
    ng_rect_t tex_coords = (ng_rect_t){ 0.0f, 0.0f, 0.0f, 0.0f };
    // if (tmpl && tmpl->texture) {
    //     if (tmpl->drawable) {
    //         tmpl->drawable->setTextureSampler("colorMap", tmpl->texture);
    //     }

    //     texture_size = tmpl->texture->sizeInPoints();
    //     tex_coords   = tmpl->texture->texcoordsForImage();
    // }

    uint32_t cols = (tmpl->texture_frame_width > 1)  ? tmpl->texture_frame_width  : 1;
    uint32_t rows = (tmpl->texture_frame_height > 1) ? tmpl->texture_frame_height : 1;

    // tmpl->texture_frame_size.x = (float)(texture_size.x) / cols;
    // tmpl->texture_frame_size.y = (float)(texture_size.y) / rows;

    // tmpl->texture_frame_coords.x = tex_coords.p2.x / (float)(cols);
    // tmpl->texture_frame_coords.y = tex_coords.p2.y / (float)(rows);
}

static void ps_load_template(particle_emitter_t* e, emitter_template_t* template)  {
    if (!template) {
        NG_ASSERT(0 && "Template is null");
        return;
    }
    
    e->emitter_template = template;
    e->name = template->name;
    e->mipmapped = template->mipmapped;
    e->burst = template->burst;
    e->particle_type = template->particle_type;
    e->emitter_type = template->emitter_type;

    // e->render_group = template->render_group;
    // if (e->render_group) {
    //     e->render_flags = 0x20000;
    // }

    e->position_variance     = template->position_variance;
    e->particle_lifespan     = template->particle_lifespan;
    e->particle_lifespan_base = template->particle_lifespan;
    e->gravity              = template->gravity;
    e->wind_factor           = template->wind_factor;

    e->start_color1  = template->start_color1;
    e->end_color1    = template->end_color1;
    e->start_color2  = template->start_color2;
    e->end_color2    = template->end_color2;
    e->has_end_color  = template->has_end_color;

    e->size_split_axis   = template->size_split_axis;
    e->size_x_curve      = template->size_x_curve;
    e->size_y_curve      = template->size_y_curve;
    e->rotate_to_direction = template->rotate_to_direction;
    e->absolute_angle    = template->absolute_angle;
    e->angle_curve       = template->angle_curve;
    e->speed_curve       = template->speed_curve;
    e->rotation_curve    = template->rotation_curve;
    e->alpha_curve       = template->alpha_curve;
    e->color_curve       = template->color_curve;
    e->gravity_curve     = template->gravity_curve;
    e->wind_factor_curve = template->wind_factor_curve;

    e->max_particles       = template->max_particles;
    e->max_particles_base   = template->max_particles;
    e->min_emission_factor  = template->min_emission_factor;
    e->max_emission_factor  = template->max_emission_factor;
    e->duration           = template->duration;
    // e->color_function      = NULL;

    // e->line_position       = template->line_position;
    e->emission_offset     = template->offset;
    e->emission_scale      = (ng_point_t){1.0f, 1.0f};

    // e->texture_data           = template->texture_data;
    e->texture_name              = template->texture_name;
    e->texture_animation_type    = template->texture_animation_type;
    e->texture_frame_rate        = template->texture_frame_rate;
    e->texture_frame_width       = template->texture_frame_width;
    e->texture_frame_height      = template->texture_frame_height;
    e->texture_frame_anchor      = template->texture_frame_anchor;
    e->texture_frame_anchor_type = template->texture_frame_anchor_type;

    // e->shader_descriptor = template->shader_descriptor;

    float avgLifespan = (e->particle_lifespan.y + e->particle_lifespan.x) * 0.5f;
    e->emission_rate = (float)e->max_particles / avgLifespan;
    e->delta_time   = 0.0f;

    // bool threadsPref = GGUserPrefs::getBool(&defaultPrefs, "particleThreads", true);
    // int deviceThreads = GGGraphics::SharedObject()->_device->renderThreadCount();
    
    // e->asyncStepEnabled = (threadsPref && deviceThreads > 0);

    // GGGraphicsDrawable::Options options;
    // options.isStreamed = true;

    // e->drawable = GGNew<GGGraphicsDrawable>();
    
    // uint32_t primitive_count = e->getPrimitiveCount(); // Appel de vtable[0x2f]
    // e->drawable->init(primitive_count, GGIndexedTriangles, options);

    // e->drawable->setTextureSampler("colorMap", template->texture_data);
    // e->renderMatrix.bind("modelViewProj", e->drawable);
    // e->renderColor.bind("color", e->drawable);

    particle_emitter_setup_arrays(e);
}

static particle_system_t* ps_new_with_name(ng_string_t name, uint8_t no_cache) {
    ng_string_t emitterName = str_append(state->arena, name, NG_STRING(".emitter"));

    // TODO: cache
    emitter_template_t** templates = ps_load_templates(emitterName);

    particle_system_t* system = ARENA_ALLOC(state->arena, particle_system_t);

    if (templates) {
        for(uint32_t i = 0; i < ng_arrlenu(templates); i++) {
            emitter_template_t* template = templates[i];
            particle_emitter_t* emitter = ARENA_ALLOC(state->arena, particle_emitter_t);
            ps_load_template(emitter, template);
            ng_arrpush(system->emitters, emitter);
        }
    }

    return system;
}

static void ps_particle_system_position(particle_system_t* self, ng_point_t pos, ng_point_t scale, float angle) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (!emitter) {
            continue;
        }

        emitter->emission_angle = angle;
        emitter->emission_offset = pos;
        emitter->emission_scale  = scale;
    }
}

static void ps_particle_system_wind(particle_system_t* self, ng_point_t wind) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (!emitter) {
            continue;
        }

        emitter->wind_factor = wind;
    }
}

static uint8_t ps_particle_emitter_is_stopped(particle_emitter_t* self) {
    // int lockResult = mtx_lock(&self->_mutex);
    // if (lockResult != 0) {
    //     std_Throw_C_error(lockResult);
    // }

    bool isStopped = true;

    if (self->active) {
        float duration = self->duration;

        if (duration <= 0.0f || self->elapsed_time <= duration || self->particle_count > 0) {
            isStopped = false;
        }
    }

    // mtx_unlock(&self->_mutex);

    return (uint8_t)isStopped;
}

static uint8_t ps_particle_system_is_stopped(particle_system_t* self) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (emitter && !ps_particle_emitter_is_stopped(emitter)) {
            return 0;
        }
    }
    return 1;
}

static void attached_emitter_free(attached_emitter_t* self) {
    self->emitter = NULL;
}

static void ps_particle_system_die(particle_system_t* self, uint8_t state) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (!emitter) {
            continue;
        }

        emitter->die = state;
    }
}

static uint8_t particle_emitter_update_particles(particle_emitter_t* self, float delta) {
    // TODO:
    // particle_emitter_template_t* template = self->emitter_template;

    // if (template && template->texture) {
        
    //     GGGraphicsDevice* device = GGGraphics_SharedObject()->_device;
    //     GGGraphicsDevice_waitForTasks(device, self->_taskGroup);
    //     self->_taskGroup = 0;

    //     // int lockResult = mtx_lock(&self->_mutex);
    //     // if (lockResult != 0) {
    //     //     std_Throw_C_error(lockResult);
    //     // }

    //     // Only process simulation step if not paused
    //     if (!self->paused) {
    //         self->delta_time += delta;

    //         if (!self->async_step_enabled) {
    //             // Synchronous step on current thread
    //             GGParticleEmitter_stepParticlesAsync(self);
    //         } else {
    //             // Asynchronous step dispatched to worker thread
    //             GGRetain(self);
    //             self->task_group = GGGraphicsDevice_runAsync(
    //                 device, 
    //                 GGParticleEmitter_stepParticlesAsyncProc, 
    //                 self
    //             );
    //         }
    //     }

    //     // mtx_unlock(&self->_mutex);
    // }

    return 0;
}

static void ps_particle_system_update(particle_system_t* self, float delta) {
   for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (!emitter) {
            continue;
        }

        if (!ps_particle_emitter_is_stopped(emitter)) {
            particle_emitter_update_particles(emitter, delta);
        }
    }
}

static void particle_emitter_restart(particle_emitter_t* self) {
    // int lockResult = mtx_lock(&self->_mutex);
    // if (lockResult != 0) {
    //     std_Throw_C_error(lockResult);
    // }

    float averageLifespan = (self->particle_lifespan.y + self->particle_lifespan.x) * 0.5f;
    self->emission_rate = (float)self->max_particles / averageLifespan;

    particle_emitter_setup_arrays(self);

    self->delta_time = 0.0f;

    // mtx_unlock(&self->_mutex);
}

static void particle_emitter_fast_forward(particle_emitter_t* self, float seconds) {
    // int lockResult = mtx_lock(&self->_mutex);
    // if (lockResult != 0) {
    //     std_Throw_C_error(lockResult);
    // }

    if (!self->paused) {
        int32_t additionalTicks = (int32_t)floorf(seconds / 0.1f);
        int32_t totalTicks = self->fast_forward + additionalTicks; 

        const int32_t MAX_FAST_FORWARD_TICKS = 300; // 0x12C
        if (totalTicks > MAX_FAST_FORWARD_TICKS) {
            totalTicks = MAX_FAST_FORWARD_TICKS;
        }

        self->fast_forward = totalTicks;
    }

    // mtx_unlock(&self->_mutex);
}

static void particle_system_fast_forward(particle_system_t* self, float seconds) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (!emitter) {
            continue;
        }

        particle_emitter_fast_forward(emitter, seconds);
    }
}