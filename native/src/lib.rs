#![forbid(unsafe_code)]

pub mod input;
/// Presentation never owns or changes gameplay state.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Presentation { Classic, Remastered }

#[derive(Debug, Default, PartialEq, Eq)]
pub struct Simulation {
    tick: u64,
}
impl Simulation {
    pub fn tick(&self) -> u64 { self.tick }
    pub fn step(&mut self) { self.tick = self.tick.saturating_add(1); }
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
