#![forbid(unsafe_code)]

pub mod input;
pub mod animation_motion;
pub mod animation_cursor;
pub mod animation_frame;
pub mod animation_clip;
pub mod original_rng;
pub mod animation_variation;
pub mod controller_decode;
pub mod controller_status;
pub mod state_zero_input;
pub mod character_state;
use input::{InputFrame, InputTracker};
/// Presentation never owns or changes gameplay state.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Presentation { Classic, Remastered }

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Simulation {
    tick: u64,
    input_tracker: InputTracker,
    input_frame: InputFrame,
    character: character_state::CharacterState,
}
impl Simulation {
    pub fn tick(&self) -> u64 { self.tick }
    pub fn step(&mut self) { self.step_with_input(self.input_frame.held); }
    pub fn step_with_input(&mut self, held: u16) {
        self.input_frame = self.input_tracker.sample(held);
        self.tick = self.tick.saturating_add(1);
    }
    pub fn input(&self) -> InputFrame { self.input_frame }
    pub fn character(&self) -> &character_state::CharacterState { &self.character }
    /// Explicit partial gameplay step; caller must establish the recovered subpath.
    pub fn step_state_zero(&mut self, held: u16, e4: u16, e8: u16, dc: u16, mode: i32) -> state_zero_input::Transition {
        self.step_with_input(held);
        self.character.apply_state_zero(self.input_frame, e4, e8, dc, mode)
    }
    /// Evaluate the recovered state-zero subpath using this tick's input.
    /// Caller supplies original runtime masks and mode; no guessed defaults.
    pub fn state_zero_transition(&self, e4: u16, e8: u16, dc: u16, mode: i32) -> state_zero_input::Transition {
        state_zero_input::transition(self.input_frame, e4, e8, dc, mode)
    }
}

/// Proposed 60 Hz clock; original timing still requires validation.
/// Integer scaled nanoseconds avoid rounding each 1/60-second interval.
#[derive(Debug, Default)]
pub struct Clock { phase: u128 }
impl Clock {
    pub fn advance(&mut self, elapsed: std::time::Duration, max_steps: u32) -> u32 {
        self.phase = self.phase.saturating_add(elapsed.as_nanos().saturating_mul(60));
        let steps = (self.phase / 1_000_000_000).min(u128::from(max_steps)) as u32;
        self.phase -= u128::from(steps) * 1_000_000_000;
        steps
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    use std::time::Duration;
    #[test]
    fn input_is_sampled_once_per_tick() {
        let mut simulation = Simulation::default();
        simulation.step_with_input(3);
        assert_eq!(simulation.input().pressed, 3);
        simulation.step();
        assert_eq!(simulation.input().held, 3);
        assert_eq!(simulation.input().pressed, 0);
        simulation.step_with_input(2);
        assert_eq!(simulation.input().released, 1);
        assert_eq!(simulation.tick(), 3);
    }
    #[test]
    fn state_zero_uses_sampled_edges() {
        use state_zero_input::Transition;
        let mut sim = Simulation::default();
        sim.step_with_input(3);
        assert_eq!(sim.state_zero_transition(1,2,4,0), Transition::ResetTo(12));
        sim.step();
        assert_eq!(sim.state_zero_transition(1,2,4,0), Transition::Unchanged);
        sim.step_with_input(0);
        sim.step_with_input(2);
        assert_eq!(sim.state_zero_transition(1,2,4,1), Transition::ResetTo(18));
    }
    #[test]
    fn simulation_owns_character_transition() {
        use state_zero_input::Transition;
        let mut sim = Simulation::default();
        assert_eq!(sim.step_state_zero(3,1,2,4,0), Transition::ResetTo(12));
        assert_eq!(sim.character().animation, 12);
        assert_eq!(sim.character().frame, 0);
        assert_eq!(sim.step_state_zero(3,1,2,4,0), Transition::Unresolved);
        assert_eq!(sim.character().animation, 12);
        assert_eq!(sim.tick(), 2);
    }
    #[test]
    fn exact_second() {
        let mut clock = Clock::default();
        assert_eq!(clock.advance(Duration::from_secs(1), 60), 60);
    }
    #[test]
    fn bounded_catchup_preserves_debt() {
        let mut clock = Clock::default();
        assert_eq!(clock.advance(Duration::from_secs(1), 8), 8);
        assert_eq!(clock.advance(Duration::ZERO, 60), 52);
    }
    #[test]
    fn partition_invariant() {
        let mut clock = Clock::default();
        let ticks: u32 = (0..100).map(|_| clock.advance(Duration::from_millis(10), 8)).sum();
        assert_eq!(ticks, 60);
    }
    #[test]
    fn presentation_switch_preserves_state() {
        let mut simulation = Simulation::default();
        simulation.step();
        let mut presentation = Presentation::Classic;
        assert_eq!(presentation, Presentation::Classic);
        presentation = Presentation::Remastered;
        assert_eq!(presentation, Presentation::Remastered);
        assert_eq!(simulation.tick(), 1);
    }
}
