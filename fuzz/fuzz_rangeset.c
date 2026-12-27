/* libFuzzer entry point. See test/model.h for how the input is read. */
#include "../test/model.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    model_run(data, size);
    return 0;
}
