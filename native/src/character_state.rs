//! Partial native character state. Only confirmed reset effects are applied.
use crate::{input::InputFrame, state_zero_input::{transition, Transition}};

#[derive(Debug, Default, Clone, Copy, PartialEq, Eq)]
pub struct CharacterState {
    pub animation: u32,
    pub frame: u32,
    pub auxiliary: i32,
}
impl CharacterState {
    /// Call only from the recovered state-zero subpath. Other states are unresolved.
    pub fn apply_state_zero(&mut self, input: InputFrame, e4: u16, e8: u16, dc: u16, mode: i32) -> Transition {
        if self.animation != 0 { return Transition::Unresolved; }
        let outcome = transition(input, e4, e8, dc, mode);
        if let Transition::ResetTo(index) = outcome {
            self.animation = index;
            self.frame = 0;
            self.auxiliary = 0;
        }
        outcome
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    use crate::input::InputTracker;
    #[test]
    fn transition_resets_state_and_does_not_reenter() {
        let mut s = CharacterState { animation: 0, frame: 7, auxiliary: 9 };
        let mut t = InputTracker::default();
        assert_eq!(s.apply_state_zero(t.sample(3),1,2,4,0),Transition::ResetTo(12));
        assert_eq!(s,CharacterState { animation: 12, frame: 0, auxiliary: 0 });
        s.frame = 2;
        assert_eq!(s.apply_state_zero(t.sample(3),1,2,4,0),Transition::Unresolved);
        assert_eq!(s.frame,2);
    }
    #[test]
    fn unresolved_and_unchanged_preserve_state() {
        let mut s = CharacterState { animation: 0, frame: 7, auxiliary: 9 };
        let before = s;
        let mut t = InputTracker::default();
        assert_eq!(s.apply_state_zero(t.sample(1),1,2,4,0),Transition::Unchanged);
        assert_eq!(s,before);
        assert_eq!(s.apply_state_zero(t.sample(4),1,2,4,0),Transition::Unresolved);
        assert_eq!(s,before);
    }
}
