#include <emscripten/bind.h>

namespace corrupt {
int wasm_test() { return 58; }
} // namespace corrupt

EMSCRIPTEN_BINDINGS(corrupt_module) {
  emscripten::function("wasmTest", &corrupt::wasm_test);
}
