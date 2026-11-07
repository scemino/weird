static int32_t ps_render_group_state[kGGMaxRenderGroups] = { 1, 0, 0, 0, 0, 0 };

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
    emitter_template_t* e = ARENA_ZALLOC(arena, emitter_template_t);
    e->name = ng_dict_str(j_emitter, NG_STRING("name"));
    e->particle_type = ng_dict_int_or(j_emitter, NG_STRING("particleType"), 0);
    e->emitter_type = ng_dict_int_or(j_emitter, NG_STRING("emitterType"), 0);
    e->mipmapped = ng_dict_int_or(j_emitter, NG_STRING("mipmapped"), true);
    e->burst = ng_dict_int_or(j_emitter, NG_STRING("burst"), false);

    ng_rect_t line_rect = ng_dict_rect_or(j_emitter, NG_STRING("linePosition"), (ng_rect_t){0.0f, 0.0f, 0.0f, 0.0f});
    e->line_position.p1 = (ng_point_t){line_rect.x1, line_rect.y1};
    e->line_position.p2 = (ng_point_t){line_rect.x2, line_rect.y2};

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

        ng_pack_data data = ng_packs_read(state->arena, e->texture_name);
        if(data.size) {
            e->texture_name = e->texture_name;
            e->texture_type = NG_IMAGE_TYPE_PNG;
        } else {
            ng_string_t texture_name = str_substr(e->texture_name, 0, e->texture_name.size - 4);
            texture_name = str_append(arena, texture_name, NG_STRING(".ktxbz"));
            e->texture_name = texture_name;
            e->texture_type = NG_IMAGE_TYPE_KTX;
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
    // the shader descriptor is a name such as "Add+VC", "Normal+VC" or "Screen+VC" in the emitter data
    e->shader_descriptor = ng_dict_str(j_emitter, NG_STRING("shader"));
    return e;
}

static emitter_template_t** ps_load_templates_dict(ng_dictionary_t* j_templates) {
    ng_array_t *j_emitters = ng_dict_arr(j_templates, NG_STRING("emitters"));
    uint32_t emitter_count = ng_arr_count(j_emitters);
    emitter_template_t** templates = NULL;
    for (uint32_t i = 0; i < emitter_count; i++) {
        ng_value_t emitter_v = ng_arr_v(j_emitters, i);
        emitter_template_t* template = ps_new_emitter_template(state->arena, ng_dict(emitter_v));
        ng_arrpush(templates, template);
    }
    return templates;
}

static emitter_template_t** ps_load_templates(ng_string_t name) {
    ng_dictionary_t* j_templates = ng_dict(ng_packs_read_dict(name));
    return ps_load_templates_dict(j_templates);
}

static void particle_emitter_setup_arrays(particle_emitter_t* e) {
    if (e->max_particles == 0) {
        e->max_particles = 1;
    }
    // like the original (free + malloc), the arrays are sized by max_particles
    free(e->particles);
    free(e->quads);
    e->particles = (particle_data_t*)malloc(sizeof(particle_data_t) * e->max_particles);
    e->quads = (ps_quad_t*)malloc(sizeof(ps_quad_t) * e->max_particles);

    e->particle_count = 0;
    e->emit_counter = 0.0f;
    e->active = true;

    emitter_template_t* tmpl = e->emitter_template;
    ng_point_t texture_size = (ng_point_t){ 0.0f, 0.0f };
    ng_point_t coords = (ng_point_t){ 1.0f, 1.0f };
    if (tmpl) {
        sg_view view = tmpl->texture_type == NG_IMAGE_TYPE_KTX ? ng_load_ktx(tmpl->texture_name) : ng_load_png(tmpl->texture_name);
        sg_image img = sg_query_view_image(view);
        texture_size = (ng_point_t){ (float)sg_query_image_width(img), (float)sg_query_image_height(img) };
    }

    float cols = (float)(e->texture_frame_width > 1 ? e->texture_frame_width : 1);
    float rows = (float)(e->texture_frame_height > 1 ? e->texture_frame_height : 1);

    e->texture_frame_size.x = texture_size.x / cols;
    e->texture_frame_size.y = texture_size.y / rows;
    e->texture_frame_coords.x = coords.x / cols;
    e->texture_frame_coords.y = coords.y / rows;
}

static void ps_load_template(particle_emitter_t* e, emitter_template_t* template)  {
    if (!template) {
        NG_ASSERT(0 && "Template is null");
        return;
    }
    e->particles = NULL;
    e->quads = NULL;
    
    e->emitter_template = template;
    e->xscale = 1.0f;
    e->yscale = 1.0f;
    e->name = template->name;
    e->mipmapped = template->mipmapped;
    e->burst = template->burst;
    e->particle_type = template->particle_type;
    e->emitter_type = template->emitter_type;

    e->render_group = template->render_group;
    if (e->render_group) {
        e->render_flags = 0x20000;
    }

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

    e->line_position       = template->line_position;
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

    particle_system_t* system = ARENA_ZALLOC(state->arena, particle_system_t);

    if (templates) {
        for(uint32_t i = 0; i < ng_arrlenu(templates); i++) {
            emitter_template_t* template = templates[i];
            particle_emitter_t* emitter = ARENA_ZALLOC(state->arena, particle_emitter_t);
            ps_load_template(emitter, template);
            ng_arrpush(system->emitters, emitter);
        }
    }

    return system;
}

static int32_t ps_emitter_type_get(particle_system_t* self) {
    uint32_t count = ng_arrlenu(self->emitters);
    if (count == 0) {
        return -1;
    }
    int32_t type = (int32_t)self->emitters[0]->emitter_type;
    for (uint32_t i = 0; i < count; i++) {
        if ((int32_t)self->emitters[i]->emitter_type != type) {
            return -1;
        }
    }
    return type;
}

static int32_t ps_emitter_type(particle_system_t* self, int32_t type) {
    if (type != -1) {
        if (type <= 2) {
            if (ps_emitter_type_get(self) == -1) {
                return -1;
            }
            for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
                self->emitters[i]->emitter_type = type;
            }
            return type;
        }
        fprintf(stderr, "GGParticleSystem: invalid emitter type %d\n", type);
    }
    return ps_emitter_type_get(self);
}

static void ps_render_group(particle_system_t* self, uint32_t group) {
    uint32_t old_group = self->render_group;
    self->render_group = (old_group & ~kGGRenderGroupID) | group;
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (emitter->render_group == (old_group & 0xffff)) {
            emitter->render_group = group;
        }
    }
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

        emitter->wind = wind;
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

// Each of the original RANDOM_* functions has its own static seed initialised with time(NULL)
static float ps_random_0_to_1(void) {
    static int32_t seed;
    static bool init;
    if (!init) {
        seed = (int32_t)time(NULL);
        init = true;
    }
    seed = (int32_t)((uint32_t)seed * 0x41a7u);
    return (float)(seed & 0x7fffffff) * 4.65661287e-10f;
}

static float ps_curve_lookup(const particle_curve_t* self, float t) {
    if (!self->has_curve) {
        if (self->type == 0) {
            return self->start_value1;
        }
        if (self->type == 1) {
            return ps_random_0_to_1() * (self->start_value2 - self->start_value1) + self->start_value1;
        }
        return 1.0f;
    }

    // index of the first point with x > t
    int32_t idx = 0;
    while (idx < MAX_CURVE_POINTS && t >= self->curve1[idx].x) {
        idx++;
    }

    if (self->count1 == 0 || idx >= (int32_t)self->count1) {
        return 1.0f;
    }

    // the original reads the previous point from memory that is (0, 0) when idx == 0
    ng_point_t prev = idx > 0 ? self->curve1[idx - 1] : (ng_point_t){0.0f, 0.0f};
    ng_point_t cur = self->curve1[idx];
    float range = self->curve_max - self->curve_min;
    float v0 = range * prev.y + self->curve_min;
    float v1 = range * cur.y + self->curve_min;
    return (t - prev.x) / (cur.x - prev.x) * (v1 - v0) + v0;
}

static float ps_random_minus_1_to_1(void) {
    static int32_t seed;
    static bool init;
    if (!init) {
        seed = (int32_t)time(NULL);
        init = true;
    }
    seed = (int32_t)((uint32_t)seed * 0x41a7u);
    return (float)seed * 4.65661287e-10f;
}

// GGRenderNode::absolutePosition/absoluteRotation/absoluteXYScale (vtable 0x1a0/0x1a8/0x1c8).
// The emitter has no parent node in the port, so only the "!_parent" branches are used.
static ng_point_t ps_emitter_absolute_position(particle_emitter_t* self) { return self->node_position; }
static float ps_emitter_absolute_rotation(particle_emitter_t* self) { return self->rotation; }
static ng_point_t ps_emitter_absolute_xy_scale(particle_emitter_t* self) { return (ng_point_t){self->xscale, self->yscale}; }
// GGRenderNode::premultAlpha (vtable 0x1f0) is a setter storing _premultAlpha
static uint8_t ps_emitter_premult_alpha(particle_emitter_t* self) { return self->premult_alpha; }

static const int32_t ps_noise_seed[6][3] = {
    {0x00003d73, 0x000c0ae5, 0x5208dd0d},
    {0x00003e05, 0x000c0c55, 0x5209d107},
    {0x00003e87, 0x000c1247, 0x52098cc5},
    {0x00003f7d, 0x000c1de9, 0x5208d367},
    {0x00004067, 0x000c1e19, 0x5209d293},
    {0x00004205, 0x000c20cf, 0x5209dc21},
};

static double ps_smoothed_noise(int32_t x, const int32_t* seed) {
    uint32_t a = (uint32_t)seed[0], b = (uint32_t)seed[1], c = (uint32_t)seed[2];
    uint32_t xs[3] = {(uint32_t)(x - 1), (uint32_t)x, (uint32_t)(x + 1)};
    static const double w[3] = {0.25, 0.5, 0.25};
    double total = 0.0;
    for (int i = 0; i < 3; i++) {
        uint32_t n = (xs[i] << 13) ^ xs[i];
        uint32_t v = ((a * n * n + b) * n + c) & 0x7fffffffu;
        total += (1.0 - (double)(int32_t)v * 9.3132257461547852e-10) * w[i];
    }
    return total;
}

static double ps_perlin_noise_ex(double x, double persistence) {
    double total = 0.0;
    double frequency = 1.0;
    double amplitude = 1.0;
    for (int32_t octave = 0; octave < 6; octave++) {
        double fx = frequency * x;
        int32_t ix = (int32_t)fx;
        double n0 = ps_smoothed_noise(ix, ps_noise_seed[octave]);
        double n1 = ps_smoothed_noise(ix + 1, ps_noise_seed[octave]);
        double w = 0.5 - cos((fx - (double)ix) * 3.141592653589793) * 0.5;
        total += ((n1 - n0) * w + n0) * amplitude;
        frequency *= 2.0;
        amplitude *= persistence;
    }
    return total;
}

static float ps_lerp_clamped(float a, float b, float t) {
    if (t <= 0.0f) return a;
    if (t >= 1.0f) return b;
    return (1.0f - t) * a + b * t;
}

// value of a curve at emission time: random between start_value1 and start_value2 if type != 0
static float ps_curve_start_value(const particle_curve_t* curve) {
    if (curve->type) {
        return ps_random_0_to_1() * (curve->start_value2 - curve->start_value1) + curve->start_value1;
    }
    return curve->start_value1;
}

static color_t ps_lerp_color(color_t c1, color_t c2, float t) {
    return (color_t){
        ps_lerp_clamped(c1.r, c2.r, t),
        ps_lerp_clamped(c1.g, c2.g, t),
        ps_lerp_clamped(c1.b, c2.b, t),
        ps_lerp_clamped(c1.a, c2.a, t)
    };
}

static void particle_emitter_init_particle(particle_emitter_t* self, particle_data_t* particle) {
    float lx = 0.0f, ly = 0.0f;

    if (self->emitter_type == 1) {
        float t = ps_random_0_to_1();
        ly = ps_lerp_clamped(self->line_position.p1.y, self->line_position.p2.y, t);
        lx = ps_lerp_clamped(self->line_position.p1.x, self->line_position.p2.x, t);
    } else if (self->emitter_type == 2) {
        lx = ps_lerp_clamped(self->line_position.p1.x, self->line_position.p2.x, ps_random_0_to_1());
        ly = ps_lerp_clamped(self->line_position.p1.y, self->line_position.p2.y, ps_random_0_to_1());
    }

    float vx = ps_random_minus_1_to_1() * self->position_variance.x + lx;
    float vy = ps_random_minus_1_to_1() * self->position_variance.y + ly;
    const float* m = self->emission_matrix;
    particle->position.x = vx * m[0] + vy * m[4] + m[12];
    particle->position.y = vx * m[1] + vy * m[5] + m[13];

    ng_point_t abs_scale = ps_emitter_absolute_xy_scale(self);
    particle->scale.x = self->emission_scale.x * abs_scale.x;
    particle->scale.y = self->emission_scale.y * abs_scale.y;

    particle->start_speed = ps_curve_start_value(&self->speed_curve);

    float angle = ps_curve_start_value(&self->angle_curve);
    if (!self->absolute_angle) {
        angle -= self->emission_angle;
        angle -= ps_emitter_absolute_rotation(self);
    }
    particle->start_angle = angle;

    particle->start_rotation = ps_curve_start_value(&self->rotation_curve);

    float size_x = ps_curve_start_value(&self->size_x_curve);
    particle->start_size.x = size_x;
    particle->start_size.y = self->size_split_axis ? ps_curve_start_value(&self->size_y_curve) : size_x;

    particle->rotate_to_direction = self->rotate_to_direction;
    particle->gravity = (ng_point_t){0.0f, 0.0f};

    float life = ps_random_0_to_1() * (self->particle_lifespan.y - self->particle_lifespan.x) + self->particle_lifespan.x;
    particle->time_to_live = life;
    particle->total_life_time = life;
    particle->particle_size_split_axis = self->size_split_axis;

    color_t start = ps_lerp_color(self->start_color1, self->start_color2, ps_random_0_to_1());
    color_t end = start;
    if (self->has_end_color) {
        end = ps_lerp_color(self->end_color1, self->end_color2, ps_random_0_to_1());
    }
    particle->start_color = start;
    particle->end_color = end;

    uint32_t frame_start = 0;
    if (self->texture_animation_type != 1) {
        frame_start = (uint32_t)(int32_t)(ps_random_0_to_1() * (float)self->texture_frame_count);
    }
    if (frame_start > self->texture_frame_count - 1) {
        frame_start = self->texture_frame_count - 1;
    }
    particle->texture_frame_start = frame_start;

    static const ng_point_t anchor_points[9] = {
        {0, 0}, {-1, -1}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}
    };
    int32_t anchor_type = self->texture_frame_anchor_type;
    anchor_type = anchor_type < 0 ? 0 : (anchor_type > 8 ? 8 : anchor_type);
    self->texture_frame_anchor = anchor_points[anchor_type];
}

static void particle_emitter_add_particle(particle_emitter_t* self) {
    if (self->particle_count != self->max_particles) {
        particle_emitter_init_particle(self, &self->particles[self->particle_count]);
        self->particle_count++;
    }
}

static void particle_emitter_set_particle_vertices(particle_emitter_t* self, const particle_data_t* p, ps_quad_t* quad) {
    float rot = -p->rotation * 0.0174532924f;
    float hw = fmaxf(0.0f, p->size.x * 0.5f);
    float hh = fmaxf(0.0f, p->size.y * 0.5f);
    float c = cosf(rot);
    float s = sinf(rot);
    float ax = self->texture_frame_anchor.x;
    float ay = self->texture_frame_anchor.y;

    float s_hw = s * hw;
    float c_hh = c * hh;
    float ns_hh = -s * hh;
    float c_hw = c * hw;

    float x0 = -1.0f - ax, x1 = 1.0f - ax;
    float y0 = -1.0f - ay, y1 = 1.0f - ay;

    quad->bl.x = y0 * ns_hh + x0 * c_hw + p->position.x;
    quad->bl.y = y0 * c_hh + x0 * s_hw + p->position.y;
    quad->br.x = y0 * ns_hh + c_hw * x1 + p->position.x;
    quad->br.y = s_hw * x1 + y0 * c_hh + p->position.y;
    quad->tl.x = x0 * c_hw + ns_hh * y1 + p->position.x;
    quad->tl.y = c_hh * y1 + x0 * s_hw + p->position.y;
    quad->tr.x = ns_hh * y1 + c_hw * x1 + p->position.x;
    quad->tr.y = c_hh * y1 + s_hw * x1 + p->position.y;
}

static void particle_emitter_set_particle_tex_coords(particle_emitter_t* self, const particle_data_t* p, ps_quad_t* quad) {
    uint32_t frame = p->texture_frame_start;

    if (self->texture_animation_type == 1) {
        int32_t last = (int32_t)self->texture_frame_count - 1;
        int32_t idx = (int32_t)((float)self->texture_frame_count * p->percent_alive);
        if (idx >= 0) {
            if (idx > last) idx = last;
            frame += idx;
        }
    } else if (self->texture_animation_type == 2) {
        frame = ((uint32_t)((int32_t)((float)self->texture_frame_rate * p->percent_alive) + (int32_t)frame)) % self->texture_frame_count;
    }

    uint32_t width = self->texture_frame_width;
    uint32_t row = frame / width;
    uint32_t col = frame - width * row;
    float v0 = (float)row * self->texture_frame_coords.y;
    float v1 = self->texture_frame_coords.y + v0;
    float u0 = (float)col * self->texture_frame_coords.x;
    float u1 = self->texture_frame_coords.x + u0;

    quad->tl.v = v0;
    quad->tr.v = v0;
    quad->bl.u = u0;
    quad->bl.v = v1;
    quad->br.v = v1;
    quad->tl.u = u0;
    quad->br.u = u1;
    quad->tr.u = u1;
}

static float ps_clamp01(float v) {
    return v >= 0.0f ? fminf(1.0f, v) : 0.0f;
}

static void particle_emitter_step_particles(particle_emitter_t* self, float delta, ps_quad_t* quads) {
    if (!(delta < 0.25f)) {
        delta = 0.0166666675f; // 0x3c888889
    }

    self->texture_frame_width = self->texture_frame_width > 1 ? self->texture_frame_width : 1;
    self->texture_frame_height = self->texture_frame_height > 1 ? self->texture_frame_height : 1;
    if (self->texture_frame_rate < 0) self->texture_frame_rate = 0;
    else if (self->texture_frame_rate > 60) self->texture_frame_rate = 60;

    float wind_x = self->wind.x * self->wind_factor.x * delta;
    float wind_y = self->wind_factor.y * self->wind.y * delta;

    ng_point_t abs_pos = ps_emitter_absolute_position(self);
    float ox = self->emission_offset.x + abs_pos.x;
    float oy = self->emission_offset.y + abs_pos.y;

    ng_point_t abs_scale = ps_emitter_absolute_xy_scale(self);
    float sx = abs_scale.x * self->emission_scale.x;
    float sy = abs_scale.y * self->emission_scale.y;

    float angle = (ps_emitter_absolute_rotation(self) + self->emission_angle) * 0.0174532924f;
    float c = cosf(angle);
    float s = sinf(angle);
    float* m = self->emission_matrix;
    memset(m, 0, sizeof(self->emission_matrix));
    m[0] = c * sx;
    m[1] = s * sx;
    m[4] = -s * sy;
    m[5] = c * sy;
    m[10] = 1.0f;
    m[12] = ox;
    m[13] = oy;
    m[15] = 1.0f;

    // animation types 3 and 4 only use the columns
    uint32_t anim = (uint32_t)self->texture_animation_type;
    self->texture_frame_count = (anim - 3 <= 1) ? self->texture_frame_width
                                                : self->texture_frame_height * self->texture_frame_width;

    if (self->active && !self->die) {
        if (self->emission_rate > 0.0f && !(self->duration > 0.0f && self->duration <= self->elapsed_time)) {
            if (!self->burst) {
                float inv_rate = 1.0f / self->emission_rate;
                float factor = 1.0f;
                if (!(1.0f <= self->max_emission_factor * self->min_emission_factor)) {
                    // asm 1400f4414-1400f444e: noise * 0.5 + 0.5, the game time is not truncated
                    double noise = ps_perlin_noise_ex((double)self->emission_noise_offset.x + state->game.game_time * 2.0,
                                                      0.5);
                    float t = (float)(noise * 0.5 + 0.5);
                    factor = ps_lerp_clamped(self->min_emission_factor, self->max_emission_factor, t);
                }

                self->emit_counter = factor * delta + self->emit_counter;
                if (self->particle_count < self->max_particles) {
                    while (!(self->emit_counter < inv_rate)) {
                        particle_emitter_add_particle(self);
                        self->emit_counter -= inv_rate;
                        if (self->particle_count >= self->max_particles) break;
                    }
                }
            } else if (self->particle_count == 0 && self->max_particles > 0) {
                do {
                    particle_emitter_add_particle(self);
                } while (self->particle_count < self->max_particles);
            }

            self->elapsed_time = delta + self->elapsed_time;
            if (self->particle_count == 0) {
                return;
            }
        }
    }

    uint8_t premult = ps_emitter_premult_alpha(self);
    int32_t i = 0;
    ps_quad_t* quad = quads;

    while (i < (int32_t)self->particle_count) {
        particle_data_t* p = &self->particles[i];

        if (p->time_to_live <= 0.0f) {
            // replace the dead particle by the last one and process this slot again
            uint32_t count = self->particle_count;
            if (count && (uint32_t)i != count - 1) {
                *p = self->particles[count - 1];
            }
            self->particle_count = count - 1;
            continue;
        }

        float pa = 1.0f - p->time_to_live / p->total_life_time;
        p->percent_alive = pa;

        float start_angle = self->angle_curve.has_curve ? ps_curve_lookup(&self->angle_curve, pa) * p->start_angle : p->start_angle;
        float speed = self->speed_curve.has_curve ? ps_curve_lookup(&self->speed_curve, pa) * p->start_speed : p->start_speed;
        float rad = start_angle * 0.0174532924f;
        float dx = sinf(rad) * speed * delta;
        float dy = cosf(rad) * speed * delta;

        float g = ps_curve_lookup(&self->gravity_curve, pa);
        float gy = g * self->gravity.y * delta + p->gravity.y;
        p->gravity.x = g * self->gravity.x * delta + p->gravity.x;
        p->gravity.y = gy;

        float w = ps_curve_lookup(&self->wind_factor_curve, pa);

        // asm 1400f4660-1400f46a0: the direction term is doubled (addss xmm12, xmm12), then gravity and wind are added
        dx = dx + dx + p->gravity.x + wind_x * w;
        dy = dy + dy + gy + wind_y * w;

        p->position.x = dx * p->scale.x + p->position.x;
        p->position.y = dy * p->scale.y + p->position.y;

        float rotation;
        if (p->rotate_to_direction) {
            rotation = atan2f(dx, dy) * 57.2957764f;
            if (rotation < 0.0f) rotation += 360.0f;
        } else {
            rotation = p->start_rotation;
            if (self->rotation_curve.has_curve) {
                rotation += ps_curve_lookup(&self->rotation_curve, pa);
            }
        }
        p->rotation = rotation;

        float cc = ps_curve_lookup(&self->color_curve, pa);
        float inv = 1.0f - cc;
        p->color.r = ps_clamp01(inv * p->end_color.r + cc * p->start_color.r);
        p->color.g = ps_clamp01(inv * p->end_color.g + cc * p->start_color.g);
        p->color.b = ps_clamp01(inv * p->end_color.b + cc * p->start_color.b);
        p->color.a = ps_curve_lookup(&self->alpha_curve, pa);

        float size_x = self->size_x_curve.has_curve ? ps_curve_lookup(&self->size_x_curve, pa) * p->start_size.x : p->start_size.x;
        float size_y = size_x;
        if (p->particle_size_split_axis) {
            size_y = self->size_y_curve.has_curve ? ps_curve_lookup(&self->size_y_curve, pa) * p->start_size.y : p->start_size.y;
        }
        p->size.y = p->scale.y * self->texture_frame_size.y * size_y;
        p->size.x = self->texture_frame_size.x * p->scale.x * size_x;
        p->time_to_live -= delta;

        if (quad) {
            float a = p->color.a;
            float r = premult ? a * p->color.r : p->color.r;
            float gg = premult ? a * p->color.g : p->color.g;
            float b = premult ? a * p->color.b : p->color.b;
            uint32_t color = (uint32_t)(uint8_t)(int32_t)(r * 255.0f)
                           | (uint32_t)(uint8_t)(int32_t)(gg * 255.0f) << 8
                           | (uint32_t)(uint8_t)(int32_t)(b * 255.0f) << 16
                           | (uint32_t)(uint8_t)(int32_t)(a * 255.0f) << 24;
            quad->bl.color = color;
            quad->br.color = color;
            quad->tl.color = color;
            quad->tr.color = color;

            particle_emitter_set_particle_vertices(self, p, quad);
            particle_emitter_set_particle_tex_coords(self, p, quad);
            quad++;
        }

        i++;
    }
}

static void particle_emitter_step_particles_async(particle_emitter_t* self) {
    ps_quad_t* quads = self->quads;

    for (int32_t i = 0; i < self->fast_forward; i++) {
        particle_emitter_step_particles(self, 0.1f, quads);
    }

    if (self->delta_time > 0.0f) {
        particle_emitter_step_particles(self, self->delta_time, quads);
    }

    self->fast_forward = 0;
    self->delta_time = 0.0f;
}

static uint8_t particle_emitter_update_particles(particle_emitter_t* self, float delta) {
    emitter_template_t* template = self->emitter_template;

    if (template) {
        // The original optionally runs the step on a worker thread; here it is always synchronous
        if (!self->paused) {
            self->delta_time += delta;
            particle_emitter_step_particles_async(self);
        }
    }

    return 0;
}

static void ps_particle_system_color(particle_system_t* self, color_t color) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        if (self->emitters[i]) {
            self->emitters[i]->color = color;
        }
    }
}

static uint8_t ps_render_group_is_enabled(uint32_t group) {
    if (group & kGGMultipleRenderGroups) {
        return 1;
    }
    uint32_t id = group & kGGRenderGroupID;
    return id < kGGMaxRenderGroups && ps_render_group_state[id] > 0;
}

static void particle_emitter_render_self(particle_emitter_t* self) {
    emitter_template_t* tmpl = self->emitter_template;
    if (self->particle_count == 0 || self->hidden || !tmpl) {
        return;
    }
    sg_view view = tmpl->texture_type == NG_IMAGE_TYPE_KTX ? ng_load_ktx(tmpl->texture_name) : ng_load_png(tmpl->texture_name);
    if(!view.id) {
        return;
    }

    if (!ps_render_group_is_enabled(self->render_group)) {
        return;
    }

    sgl_pipeline pip = state->gfx.pip;
    const ng_string_t sd = tmpl->shader_descriptor;
    if (sd.size >= 3 && memcmp(sd.data, "Add", 3) == 0) {
        pip = state->gfx.pip_blend_add;
    } else if (sd.size >= 6 && memcmp(sd.data, "Screen", 6) == 0) {
        pip = state->gfx.pip_blend_screen;
    }
    sgl_load_pipeline(pip);
    sgl_enable_texture();
    sgl_texture(view, state->gfx.smp);
    sgl_begin_quads();
    for (uint32_t i = 0; i < self->particle_count; i++) {
        const ps_quad_t* q = &self->quads[i];
        const ps_quad_vertex_t* order[4] = { &q->bl, &q->br, &q->tr, &q->tl };
        for (int32_t k = 0; k < 4; k++) {
            const ps_quad_vertex_t* v = order[k];
            // vertex colors are packed as r | g << 8 | b << 16 | a << 24 and multiplied by the node color
            uint8_t r = (uint8_t)(int32_t)((float)(v->color & 0xff) * self->color.r);
            uint8_t g = (uint8_t)(int32_t)((float)((v->color >> 8) & 0xff) * self->color.g);
            uint8_t b = (uint8_t)(int32_t)((float)((v->color >> 16) & 0xff) * self->color.b);
            uint8_t a = (uint8_t)(int32_t)((float)((v->color >> 24) & 0xff) * self->color.a);
            sgl_v2f_t2f_c4b(v->x, v->y, v->u, v->v, r, g, b, a);
        }
    }
    sgl_end();
    sgl_load_pipeline(state->gfx.pip);
}

static void particle_emitter_render_at(particle_emitter_t* self, ng_point_t pos) {
    if (self->hidden) {
        return;
    }

    sgl_push_matrix();
    sgl_translate(pos.x, pos.y, 0.0f);
    sgl_scale(self->xscale, self->yscale, 1.0f);
    sgl_rotate(-self->rotation * 0.0174532924f, 0.0f, 0.0f, 1.0f);
    particle_emitter_render_self(self);
    sgl_pop_matrix();
}

static void ps_particle_system_render(particle_system_t* self, ng_point_t pos) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (emitter && !emitter->hidden) {
            particle_emitter_render_at(emitter, pos);
        }
    }
}

static void ps_particle_system_update(particle_system_t* self, float delta) {
   for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (!emitter) {
            continue;
        }

        if (!emitter->hidden) {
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

static void ps_particle_system_restart(particle_system_t* self) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        if (self->emitters[i]) {
            particle_emitter_restart(self->emitters[i]);
            self->emitters[i]->die = 0;
        }
    }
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

static void ps_particle_system_fast_forward(particle_system_t* self, float seconds) {
    for (uint32_t i = 0; i < ng_arrlenu(self->emitters); i++) {
        particle_emitter_t* emitter = self->emitters[i];
        if (!emitter) {
            continue;
        }

        particle_emitter_fast_forward(emitter, seconds);
    }
}

static void particle_emitter_stop(particle_emitter_t* this) {
    this->particle_count = 0;
    this->active = 0;
}

static void ps_particle_system_stop(particle_system_t* this) {
    for (uint32_t i = 0; i < ng_arrlenu(this->emitters); i++) {
        if (this->emitters[i]) {
            particle_emitter_stop(this->emitters[i]);
        }
    }
}