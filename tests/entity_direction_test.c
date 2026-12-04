#include "../src/nglib.h"

int main(void) {
	assert(dir_from_angle2(230, DIR_FRONT, 37) == DIR_FRONT);
	assert(dir_from_angle2(230, DIR_BACK, 37) == DIR_LEFT);
	assert(dir_from_angle2(310, DIR_BACK, 37) == DIR_BACK);
	assert(dir_from_angle2(310, DIR_FRONT, 37) == DIR_LEFT);
	assert(dir_from_angle2(233, DIR_FRONT, 37) == DIR_LEFT);
	assert(dir_from_angle2(307, DIR_BACK, 37) == DIR_LEFT);
	return 0;
}
