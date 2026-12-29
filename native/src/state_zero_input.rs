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

/// Partial transition outcome, not the complete state handler.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Transition { Unchanged, ResetTo(u32), Unresolved }

/// Models only animation index and reset effects. Heading and audio calls
/// in the original branches remain outside this function.
pub fn transition(input: InputFrame, e4: u16, e8: u16, dc: u16, mode: i32) -> Transition {
    match select(input, e4, e8, dc) {
        Branch::HeldE4 => if input.pressed & e8 != 0 { Transition::ResetTo(12) } else { Transition::Unchanged },
        Branch::PressedE8 => Transition::ResetTo(if mode == 1 { 18 } else { 12 }),
        _ => Transition::Unresolved,
    }
}

#[cfg(test)]
mod transition_tests {
    use super::*;
    #[test]
    fn original_e8_paths() {
        for mode in [-1,0,1,2] {
            for held in [0,1] {
                for pressed in [0,2] {
                    let input = InputFrame { held: held | pressed, pressed, released: 0 };
                    let expected = match (held,pressed,mode) {
                        (1,0,_) => Transition::Unchanged,
                        (1,2,_) => Transition::ResetTo(12),
                        (0,2,1) => Transition::ResetTo(18),
                        (0,2,_) => Transition::ResetTo(12),
                        _ => Transition::Unresolved,
                    };
                    assert_eq!(transition(input,1,2,4,mode),expected);
                }
            }
        }
    }
}

 
/// E0-held subpath at 0x8002d100..0x8002d2bc, after earlier branches.
/// Returns clip and optional raw heading. Other side effects are not modeled.
pub fn e0_direction(held: u16, masks: [u16; 4], base: i32) -> (u32, Option<i32>) {
    let [cc,d0,d4,d8] = masks.map(|m| held & m != 0);
    let offset = if d4 && cc { 0xa00 }
        else if cc && d8 { 0x600 }
        else if d8 && d0 { 0x200 }
        else if d0 && d4 { 0xe00 }
        else if d4 && !cc { 0xc00 }
        else if cc && !d8 { 0x800 }
        else if d8 && !d0 { 0x400 }
        else if d0 && !d4 { 0 }
        else { return (16,None); };
    (50,Some(base.wrapping_add(offset)))
}

#[cfg(test)]
mod direction_tests {
    use super::*;
    #[test]
    fn all_direction_combinations() {
        let expected = [None,Some(0x800),Some(0),Some(0x800),Some(0xc00),Some(0xa00),Some(0xe00),Some(0xa00),Some(0x400),Some(0x600),Some(0x200),Some(0x600),Some(0xc00),Some(0xa00),Some(0x200),Some(0xa00)];
        for (held,offset) in expected.into_iter().enumerate() {
            assert_eq!(e0_direction(held as u16,[1,2,4,8],100), (if offset.is_some(){50}else{16},offset.map(|v|v+100)));
        }
    }
    #[test]
    fn raw_heading_wraps_as_mips_addu() {
        assert_eq!(e0_direction(8,[1,2,4,8],i32::MAX),(50,Some(i32::MIN+1023)));
    }
}
