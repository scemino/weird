#define BTEA_DELTA 0x9e3779b9
#define BTEA_MX (((z >> 5 ^ y << 2) + (y >> 3 ^ z << 4)) ^ ((sum ^ y) + (key[(p & 3) ^ e] ^ z)))

#if 0
// This method comes from https://en.wikipedia.org/wiki/XXTEA
static void btea(uint32_t *v, int n, const uint32_t *key) {
	uint32_t y, z, sum;
	unsigned int p, rounds, e;
	if (n > 1) { /* Coding Part */
		rounds = 6 + 52 / n;
		sum = 0;
		z = v[n - 1];
		do {
			sum += BTEA_DELTA;
			e = (sum >> 2) & 3;
			for (p = 0; p < (uint32_t)(n - 1); p++) {
				y = v[p + 1];
				z = v[p] += BTEA_MX;
			}
			y = v[0];
			z = v[n - 1] += BTEA_MX;
		} while (--rounds);
	} else if (n < -1) { /* Decoding Part */
		n = -n;
		rounds = 6 + 52 / n;
		sum = rounds * BTEA_DELTA;
		y = v[0];
		do {
			e = (sum >> 2) & 3;
			for (p = n - 1; p > 0; p--) {
				z = v[p - 1];
				y = v[p] -= BTEA_MX;
			}
			z = v[n - 1];
			y = v[0] -= BTEA_MX;
			sum -= BTEA_DELTA;
		} while (--rounds);
	}
}

static void bt_encrypt(uint32_t *v, int n, const uint32_t *key) {
	btea(v, n, key);
}

static void bt_decrypt(uint32_t *v, int n, const uint32_t *key) {
	btea(v, -n, key);
}
#endif