//! Candidate completion branch at 0x8002ccf0; caller owns state entry/reset.
use crate::original_rng::OriginalRng;
/// Called only on sequence completion. None preserves the active clip.
pub fn on_completion(counter: &mut i32, threshold_word: u32, override_byte: u8, rng: &mut OriginalRng) -> Option<u32> {
    *counter = counter.wrapping_add(1);
    if *counter <= (threshold_word & 15) as i32 { return None; }
    let clip = [2, 3, 35][usize::from(rng.next_u15() % 3)];
    Some(if override_byte == 1 { 54 } else { clip })
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn threshold_and_rng_preservation() {
        let mut r = OriginalRng::new(1); let mut c = 0;
        assert_eq!(on_completion(&mut c, 0x12, 1, &mut r), None);
        assert_eq!(on_completion(&mut c, 0x12, 1, &mut r), None);
        assert_eq!(r.state(), 1);
        assert_eq!(on_completion(&mut c, 0x12, 1, &mut r), Some(54));
        assert_eq!(c, 3); assert_eq!(r.state(), 0x41c67ea6);
    }
    #[test] fn all_remainders() {
        let mut r = OriginalRng::new(1); let mut c = 0;
        for expected in [35, 3, 2] { assert_eq!(on_completion(&mut c, 0, 0, &mut r), Some(expected)); }
    }
    #[test] fn override_is_exact() {
        let mut r = OriginalRng::new(1); let mut c = 0;
        assert_eq!(on_completion(&mut c, 0, 2, &mut r), Some(35));
    }
    #[test] fn signed_wrap() {
        let mut r = OriginalRng::new(1); let mut c = i32::MAX;
        assert_eq!(on_completion(&mut c, 0, 0, &mut r), None);
        assert_eq!(c, i32::MIN); assert_eq!(r.state(), 1);
    }
}
