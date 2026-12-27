/* Headless test runner for the sensor test ROMs, built against libmgba.
 *
 * Runs a ROM for a number of frames while feeding it scripted sensor values
 * and button presses, prints everything the ROM writes to the mGBA debug
 * log, and can save screenshots (PPM).
 *
 * usage: harness ROM FRAMES [--at FRAME NAME=VALUE]... [--shot FRAME FILE]...
 *   NAME: keys gyro tiltx tilty lux time
 *     keys  = GBA button mask (A=1, B=2, ...)
 *     gyro  = raw value passed to the emulated gyro (int32 range)
 *     tiltx/tilty = raw accelerometer values (int32 range)
 *     lux   = value returned by the luminance source (0-255)
 *     time  = unix time the RTC starts from (then runs at 60 frames/second)
 */
#include <mgba/core/core.h>
#include <mgba/core/config.h>
#include <mgba/core/log.h>
#include <mgba/core/interface.h>
#include <mgba/gba/interface.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_EVENTS 64

struct Event { int frame; char name[16]; long long value; char file[256]; };
static struct Event events[MAX_EVENTS];
static int nEvents;

static int32_t gyroZ, tiltX, tiltY;
static uint8_t lux = 0xFF;
static int rumbleState = -1, rumbleOn, rumbleOff, curFrame;

static int32_t readGyroZ(struct mRotationSource* s) { (void) s; return gyroZ; }
static int32_t readTiltX(struct mRotationSource* s) { (void) s; return tiltX; }
static int32_t readTiltY(struct mRotationSource* s) { (void) s; return tiltY; }
static uint8_t readLux(struct GBALuminanceSource* s) { (void) s; return lux; }

static void setRumble(struct mRumble* r, bool enable, uint32_t sinceLast) {
	(void) r; (void) sinceLast;
	if ((int) enable != rumbleState) {
		rumbleState = enable;
		if (enable) ++rumbleOn; else ++rumbleOff;
		printf("[frame %4d] harness: rumble motor %s\n", curFrame, enable ? "ON" : "OFF");
	}
}

static void logFn(struct mLogger* logger, int category, enum mLogLevel level, const char* format, va_list args) {
	(void) logger;
	if (level & (mLOG_DEBUG | mLOG_STUB)) {
		return;
	}
	char buf[512];
	vsnprintf(buf, sizeof(buf), format, args);
	printf("[frame %4d] %s: %s\n", curFrame, mLogCategoryName(category), buf);
}

static void saveShot(const char* path, const mColor* buffer, unsigned w, unsigned h, size_t stride) {
	FILE* f = fopen(path, "wb");
	if (!f) return;
	fprintf(f, "P6\n%u %u\n255\n", w, h);
	for (unsigned y = 0; y < h; ++y) {
		for (unsigned x = 0; x < w; ++x) {
			uint32_t c = buffer[y * stride + x];
			fputc(c & 0xFF, f);
			fputc((c >> 8) & 0xFF, f);
			fputc((c >> 16) & 0xFF, f);
		}
	}
	fclose(f);
}

int main(int argc, char** argv) {
	if (argc < 3) {
		fprintf(stderr, "usage: %s ROM FRAMES [--at FRAME NAME=VALUE]... [--shot FRAME FILE]...\n", argv[0]);
		return 2;
	}
	int frames = atoi(argv[2]);
	for (int i = 3; i < argc; ++i) {
		if (!strcmp(argv[i], "--at") && i + 2 < argc && nEvents < MAX_EVENTS) {
			struct Event* e = &events[nEvents++];
			e->frame = atoi(argv[i + 1]);
			char* eq = strchr(argv[i + 2], '=');
			if (!eq) return 2;
			snprintf(e->name, sizeof(e->name), "%.*s", (int) (eq - argv[i + 2]), argv[i + 2]);
			e->value = strtoll(eq + 1, NULL, 0);
			i += 2;
		} else if (!strcmp(argv[i], "--shot") && i + 2 < argc && nEvents < MAX_EVENTS) {
			struct Event* e = &events[nEvents++];
			e->frame = atoi(argv[i + 1]);
			strcpy(e->name, "shot");
			snprintf(e->file, sizeof(e->file), "%s", argv[i + 2]);
			i += 2;
		} else {
			fprintf(stderr, "bad argument: %s\n", argv[i]);
			return 2;
		}
	}

	static struct mLogger logger = { .log = logFn };
	mLogSetDefaultLogger(&logger);

	struct mCore* core = mCoreFind(argv[1]);
	if (!core) {
		fprintf(stderr, "not a ROM mGBA recognises: %s\n", argv[1]);
		return 1;
	}
	core->init(core);
	mCoreInitConfig(core, NULL);

	unsigned w, h;
	core->baseVideoSize(core, &w, &h);
	size_t stride = 256;
	mColor* buffer = calloc(stride * 256, sizeof(mColor));
	core->setVideoBuffer(core, buffer, stride);

	if (!mCoreLoadFile(core, argv[1])) {
		fprintf(stderr, "could not load %s\n", argv[1]);
		return 1;
	}

	static struct mRotationSource rotation = { .readTiltX = readTiltX, .readTiltY = readTiltY, .readGyroZ = readGyroZ };
	static struct GBALuminanceSource luminance = { .readLuminance = readLux };
	static struct mRumble rumble = { .setRumble = setRumble };
	core->setPeripheral(core, mPERIPH_ROTATION, &rotation);
	core->setPeripheral(core, mPERIPH_GBA_LUMINANCE, &luminance);
	core->setPeripheral(core, mPERIPH_RUMBLE, &rumble);

	core->reset(core);

	long long time0 = -1;
	int timeFrame = 0;
	for (curFrame = 0; curFrame < frames; ++curFrame) {
		for (int i = 0; i < nEvents; ++i) {
			struct Event* e = &events[i];
			if (e->frame != curFrame) continue;
			if (!strcmp(e->name, "keys")) core->setKeys(core, (uint32_t) e->value);
			else if (!strcmp(e->name, "gyro")) gyroZ = (int32_t) e->value;
			else if (!strcmp(e->name, "tiltx")) tiltX = (int32_t) e->value;
			else if (!strcmp(e->name, "tilty")) tiltY = (int32_t) e->value;
			else if (!strcmp(e->name, "lux")) lux = (uint8_t) e->value;
			else if (!strcmp(e->name, "time")) { time0 = e->value; timeFrame = curFrame; }
			else if (!strcmp(e->name, "shot")) saveShot(e->file, buffer, w, h, stride);
			else { fprintf(stderr, "unknown event: %s\n", e->name); return 2; }
		}
		if (time0 >= 0) {
			core->rtc.override = RTC_FIXED;
			core->rtc.value = time0 * 1000 + (long long) (curFrame - timeFrame) * 1000 / 60;
		}
		core->runFrame(core);
	}
	printf("harness: done, rumble on x%d, off x%d\n", rumbleOn, rumbleOff);

	core->deinit(core);
	free(buffer);
	return 0;
}
