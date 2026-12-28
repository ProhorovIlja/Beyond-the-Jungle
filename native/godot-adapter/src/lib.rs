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
    /// Reject invalid masks without advancing simulation.
    #[func]
    fn step_with_input(&mut self, held: i64) -> bool {
        let Ok(mask) = u16::try_from(held) else { return false; };
        self.simulation.step_with_input(mask);
        true
    }
    #[func]
    fn input_held(&self) -> i64 { i64::from(self.simulation.input().held) }
    #[func]
    fn input_pressed(&self) -> i64 { i64::from(self.simulation.input().pressed) }
    #[func]
    fn input_released(&self) -> i64 { i64::from(self.simulation.input().released) }
    #[func]
    fn tick(&self) -> i64 { self.simulation.tick().min(i64::MAX as u64) as i64 }
    #[func]
    fn set_remastered(&mut self, enabled: bool) {
        self.presentation = if enabled { Presentation::Remastered } else { Presentation::Classic };
    }
    #[func]
    fn is_remastered(&self) -> bool { self.presentation == Presentation::Remastered }
}
