#define RAND_MAX 0x7fffffff

static void _rnd_scramble_seed(void) {
	// marsaglia's paper says that any of 81 triplets are feasible
	//(11,21,13) was chosen, with (cba) and (>>,<<,>>)
	state->rand_seed ^= state->rand_seed >> 13;
	state->rand_seed ^= state->rand_seed << 21;
	state->rand_seed ^= state->rand_seed >> 11;
}

static uint32_t rnd_random(uint32_t max) {
	_rnd_scramble_seed();
	if (max == RAND_MAX)
		return (state->rand_seed * 0xDEADBF03);
	return (state->rand_seed * 0xDEADBF03) % (max + 1);
}

static uint32_t rnd_lcg(void) {
	state->rand_seed = state->rand_seed * 0x343FD + 0x269EC3;
	return state->rand_seed >> 16;
}

static uint32_t rnd_random_rng(uint32_t min, uint32_t max) {
	return rnd_random(max - min) + min;
}

static float rnd_randomf(void) {
	return rnd_random(RAND_MAX) / (float)RAND_MAX;
}

static float rnd_random_rngf(float min, float max) {
	return rnd_randomf() * (max - min) + min;
}

static void rnd_set_seed1(uint32_t seed) {
	if (seed == 0)
		seed++;
	state->rand_seed = seed;
}

static void rnd_set_seed(void) {
	rnd_set_seed1((uint32_t)time(0));
}

static uint32_t rnd_get_seed(void) {
	return state->rand_seed;
}

static uint8_t rnd_choose(uint8_t a, uint8_t b) {
	state->rand_seed = state->rand_seed * 0x343FD + 0x269EC3;
	return NG_TEST_BIT(state->rand_seed, 16) ? b : a;
}
