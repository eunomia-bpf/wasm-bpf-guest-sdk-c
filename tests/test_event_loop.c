#include <stdbool.h>

#include "../libbpf-wasm.h"

static int poll_calls;
static int last_fd;
static int last_timeout;
static int fail_at;
static int fail_result;
static volatile bool exiting;
static int stop_after;

int wasm_bpf_buffer_poll(bpf_object_skel program,
                         int fd,
                         int32_t sample_func,
                         uint32_t ctx,
                         char* data,
                         int max_size,
                         int timeout_ms) {
    (void)program;
    (void)sample_func;
    (void)ctx;
    (void)data;
    (void)max_size;
    poll_calls++;
    last_fd = fd;
    last_timeout = timeout_ms;
    if (poll_calls == stop_after)
        exiting = true;
    if (poll_calls == fail_at)
        return fail_result;
    /* a positive count of consumed events is not an error */
    return 1;
}

int wasm_bpf_map_fd_by_name(bpf_object_skel obj, const char* name) {
    (void)obj;
    (void)name;
    return 5;
}

static int handler(void* ctx, void* data, size_t size) {
    (void)ctx;
    (void)data;
    (void)size;
    return 0;
}

static void reset(void) {
    poll_calls = 0;
    last_fd = -1;
    last_timeout = -1;
    fail_at = -1;
    fail_result = 0;
    exiting = false;
    stop_after = -1;
}

int main(void) {
    struct bpf_map map = {.obj_ptr = 7, .name = "rb"};

    /* stops cleanly once the flag is set, after the poll that set it */
    reset();
    stop_after = 3;
    assert(bpf_buffer__run_event_loop(&map, handler, NULL, 50, &exiting) == 0);
    assert(poll_calls == 3 && last_fd == 5 && last_timeout == 50);

    /* a flag that is already set means no poll at all */
    reset();
    exiting = true;
    assert(bpf_buffer__run_event_loop(&map, handler, NULL, 50, &exiting) == 0);
    assert(poll_calls == 0);

    /* the first failing poll ends the loop and is returned */
    reset();
    fail_at = 4;
    fail_result = -EINTR;
    assert(bpf_buffer__run_event_loop(&map, handler, NULL, 0, NULL) ==
           -EINTR);
    assert(poll_calls == 4 && last_timeout == POLL_TIMEOUT_MS);

    return 0;
}
