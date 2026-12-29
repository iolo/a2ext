#pragma once
#include "capture_block.h"
#include "a2ext_shadow.h"

enum { TRACE_SIZE = 8192, DUMP_SIZE = 64 };
typedef enum { ROLLING, ARMED, TRIGGERED, FROZEN, LOST } trace_state_t;
typedef enum { STATUS, ARM, WATCH, TRACE, DUMP, PINS, SET_MODEL } operation_t;
typedef enum { MODEL_AUTO, MODEL_IIE, MODEL_IIPLUS } model_setting_t;
typedef enum { BOTH, READ, WRITE } direction_t;

typedef struct {
    direction_t direction;
    uint16_t first, last;
} filter_t;

typedef struct {
    operation_t op;
    model_setting_t setting;
    filter_t filter;
    unsigned count;
    bool aux;
} request_t;

typedef struct {
    uint32_t cycle, low, high;
} entry_t;

typedef struct {
    trace_state_t state;
    filter_t filter;
    uint32_t cycles, head, count;
    a2ext_capture_stats_t capture;
} trace_info_t;

typedef struct {
    trace_info_t info;
    a2ext_shadow_t shadow;
    model_setting_t setting;
    bool identified;
    unsigned boot_blocks;
    char banner[9];
    entry_t ring[TRACE_SIZE];
} monitor_t;

typedef struct {
    trace_info_t info;
    bool running, iie, identified, manual;
    uint32_t resets, known, switches;
    uint64_t pins;
    int16_t bytes[DUMP_SIZE]; // -1 means unknown
} reply_t;

void monitor_init(monitor_t *m, a2ext_capture_stats_t stats);
void monitor_sync(monitor_t *m, a2ext_capture_stats_t stats);
void monitor_block(monitor_t *m, const a2ext_block_t *block);
void monitor_request(monitor_t *m, const request_t *req, reply_t *reply);

// Finish one response before accepting another command.
typedef struct {
    char line[80];
    unsigned pos, head, rows;
    bool bad, end_pending;
} console_t;
bool console_next(console_t *in, const monitor_t *m);
void submit(const request_t *req, reply_t *reply);
void emit(const char *line);
void console_byte(console_t *input, uint8_t byte);
