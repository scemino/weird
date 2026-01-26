#define	RAND_MAX	0x7fffffff

static struct {
    uint32_t rand_seed;
} state_rnd;

static void _rnd_scramble_seed(void) {
    //marsaglia's paper says that any of 81 triplets are feasible
	//(11,21,13) was chosen, with (cba) and (>>,<<,>>)
	state_rnd.rand_seed ^= state_rnd.rand_seed >> 13;
	state_rnd.rand_seed ^= state_rnd.rand_seed << 21;
	state_rnd.rand_seed ^= state_rnd.rand_seed >> 11;
}

uint32_t rnd_random(uint32_t max) {
	_rnd_scramble_seed();
	if (max == RAND_MAX)
		return (state_rnd.rand_seed * 0xDEADBF03);
	return (state_rnd.rand_seed * 0xDEADBF03) % (max + 1);
}

uint32_t rnd_random_rng(uint32_t min, uint32_t max) {
	return rnd_random(max - min) + min;
}

float rnd_randomf(void) {
    return rnd_random(RAND_MAX) / (float)RAND_MAX;
}

float rnd_random_rngf(float min, float max) {
    return rnd_randomf() * (max - min) + min;
}

void rnd_set_seed1(uint32_t seed) {
    if (seed == 0)
		seed++;
	state_rnd.rand_seed = seed;
}

void rnd_set_seed(void) {
    rnd_set_seed1(time(0));
}

uint32_t rnd_get_seed(void) {
    return state_rnd.rand_seed;
}
