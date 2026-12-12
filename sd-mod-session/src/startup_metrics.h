#ifndef AM_STARTUP_METRICS_H
#define AM_STARTUP_METRICS_H
#ifdef __cplusplus
extern "C" {
#endif
enum am_startup_metric { AM_START_LIBRARY, AM_START_PAINT, AM_START_UI_READY,
                        AM_START_AUDIO, AM_START_PROJECT, AM_START_COUNT };
void am_startup_mark(unsigned stage);
void am_startup_metrics_flush(void);
#ifdef __cplusplus
}
#endif
#endif
