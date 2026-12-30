/*
 * The frame a camera gives (the names are HakiOS's /dev/hakios-camera's, whose code reads it) and where frames come from here:
 * zrodlo.c, from the service that drives the Mi 9's sensor (cepheus-aparat.c, aparat-wspolny.h).
 */
#ifndef KAMERA_H
#define KAMERA_H
#include <stdint.h>
#include <stddef.h>
struct hakios_camera_frame {
	uint32_t header_bytes, width, height, stride, bayer, black;	/* bayer: 0 RGGB; black in 10-bit steps */
	uint64_t sequence, time;					/* time: mach_absolute_time */
	uint32_t exposure_lines, line_ns, gain, gain_unity, gain_max, frame_lines, frame_lines_min, frame_lines_max, margin;
	uint32_t sensor, focus, darwin_back, darwin_front, upside_down;
	char chip[16];
};
struct hakios_camera_command { uint32_t command, bytes, a, b, c, d; };
enum { HAKIOS_CAMERA_EXPOSURE = 1, HAKIOS_CAMERA_SENSOR = 3, HAKIOS_CAMERA_FOCUS = 4 };
#define HAKIOS_CAMERA_NO_FOCUS 0xffffffffu
#define HAKIOS_CAMERA_NONE 0xffffffffu
#define HAKIOS_CAMERA_PORT_BACK 1u
#define HAKIOS_CAMERA_PORT_FRONT 2u
#define HAKIOS_CAMERA_DEVICE "aparat"
#define CAMERA_RECORDING_FPS 30
int cam_open(void);				/* a handle, -1 */
long cam_read(int, void *, size_t);		/* waits up to a second for the next frame; header, then its bytes */
long cam_write(int, const void *, size_t);	/* a command */
void cam_close(int);
#endif
