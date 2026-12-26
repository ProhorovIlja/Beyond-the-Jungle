use godot::prelude::*;
use btj_core::{Simulation, Presentation};

struct BtjExtension;
#[gdextension]
unsafe impl ExtensionLibrary for BtjExtension {}

#[derive(GodotClass)]
#[class(base=RefCounted)]
struct BtjSession {
    simulation: Simulation,
    presentation: Presentation,
    base: Base<RefCounted>,
}

#[godot_api]
impl IRefCounted for BtjSession {
    fn init(base: Base<RefCounted>) -> Self {
        Self { simulation: Simulation::default(), presentation: Presentation::Classic, base }
    }
}

#[godot_api]
impl BtjSession {
    #[func]
    fn step(&mut self) { self.simulation.step(); }
    #[func]
    fn tick(&self) -> i64 { self.simulation.tick().min(i64::MAX as u64) as i64 }
    #[func]
    fn set_remastered(&mut self, enabled: bool) {
        self.presentation = if enabled { Presentation::Remastered } else { Presentation::Classic };
    }
    #[func]
    fn is_remastered(&self) -> bool { self.presentation == Presentation::Remastered }
}
