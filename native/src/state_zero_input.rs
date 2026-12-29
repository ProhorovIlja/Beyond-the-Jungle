//! Input branch priority in retail Level 01, 0x8002cd94..0x8002ce54.
//! Caller must already be in the relevant state-zero input path.
use crate::input::InputFrame;
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Branch { HeldE4, PressedE8, PressedDc, Fallthrough }
pub fn select(input: InputFrame, e4: u16, e8: u16, dc: u16) -> Branch {
    if input.held & e4 != 0 { Branch::HeldE4 }
    else if input.pressed & e8 != 0 { Branch::PressedE8 }
    else if input.pressed & dc != 0 { Branch::PressedDc }
    else { Branch::Fallthrough }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn priority_and_edges() {
        for held in 0..8 { for pressed in 0..8 {
            let expected = match (held & 1 != 0, pressed & 2 != 0, pressed & 4 != 0) {
                (true,_,_) => Branch::HeldE4,
                (_,true,_) => Branch::PressedE8,
                (_,_,true) => Branch::PressedDc,
                _ => Branch::Fallthrough,
            };
            assert_eq!(select(InputFrame { held, pressed, released: 0 },1,2,4),expected);
        }}
    }
    #[test] fn configurable_masks() {
        let input = InputFrame { held: 0x8000, pressed: 0x8000, released: 0 };
        assert_eq!(select(input,0,0x8000,0x8000),Branch::PressedE8);
        assert_eq!(select(input,0,0,0),Branch::Fallthrough);
    }
}
