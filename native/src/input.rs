//! Native digital controller state, independent of rendering and platform input.
//! Action mapping and original gameplay semantics are not yet recovered.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct InputFrame {
    pub held: u16,
    pub pressed: u16,
    pub released: u16,
}

#[derive(Debug, Default, PartialEq, Eq)]
pub struct InputTracker {
    previous: u16,
}

impl InputTracker {
    /// Sample once per simulation tick; set bits denote held actions.
    pub fn sample(&mut self, held: u16) -> InputFrame {
        let frame = InputFrame {
            held,
            pressed: held & !self.previous,
            released: self.previous & !held,
        };
        self.previous = held;
        frame
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn held_action_does_not_repeat_press() {
        let mut tracker = InputTracker::default();
        assert_eq!(tracker.sample(1).pressed, 1);
        assert_eq!(tracker.sample(1), InputFrame { held: 1, pressed: 0, released: 0 });
        assert_eq!(tracker.sample(0).released, 1);
        assert_eq!(tracker.sample(1).pressed, 1);
    }
    #[test]
    fn simultaneous_transitions_are_independent() {
        let mut tracker = InputTracker::default();
        tracker.sample(0b011);
        assert_eq!(tracker.sample(0b110), InputFrame { held: 0b110, pressed: 0b100, released: 0b001 });
    }
}
