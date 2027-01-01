// Compile-only public SDL3 adapter contract; no device access in this probe.
#include "../sdl_input_adapter.hpp"
void compile_probe(enh::input::sdl::Pad* pad){
    enh::input::sdl::Adapter adapter;
    (void)adapter.sample(pad,{true,true,true,0});
    (void)enh::input::sdl::prompt(enh::input::pad(enh::input::Button::south),enh::input::Family::generic,pad);
}
