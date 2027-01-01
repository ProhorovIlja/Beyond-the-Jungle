#if defined(ENH_STOCK_MENU_SDL3)
#define ENH_SDL3
#endif
#include "stock_menu_sdl.hpp"

namespace {
enh::stock_menu::Provider& instance(){
    static enh::stock_menu::Provider wrapper(enh::stock_menu::sdl::translate,enh::stock_menu::sdl::window_id);
    return wrapper;
}
}
// Call on the runtime owner/main thread, after any title provider is
// registered and before the game window opens.
extern "C" int enh_install_stock_menu_input(){return instance().install()?1:0;}
// Call only on the owner thread; optional local-device assignment from runtime.
// Passing assigned=0 restores first-meaningful-input selection.
extern "C" void enh_stock_menu_set_controller(int assigned,std::uint64_t id){
    instance().preferred(assigned?std::optional<std::uint64_t>(id):std::nullopt);
}
