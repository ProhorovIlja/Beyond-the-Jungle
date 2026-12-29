//! Level 01 executable RNG at 0x80058660; seed is caller-owned.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct OriginalRng(u32);
impl OriginalRng {
    pub fn new(seed: u32) -> Self { Self(seed) }
    pub fn state(&self) -> u32 { self.0 }
    pub fn next_u15(&mut self) -> u16 {
        self.0 = self.0.wrapping_mul(0x41c64e6d).wrapping_add(0x3039);
        ((self.0 >> 16) & 0x7fff) as u16
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn reference_sequence() {
        let mut r = OriginalRng::new(1);
        for expected in [16838, 5758, 10113, 17515, 31051] {
            assert_eq!(r.next_u15(), expected);
        }
        assert_eq!(r.state(), 0xf94bdf32);
    }
    #[test] fn zero_seed() {
        let mut r = OriginalRng::new(0);
        assert_eq!(r.next_u15(), 0);
        assert_eq!(r.state(), 12345);
    }
    #[test] fn high_bit_seed() {
        let mut r = OriginalRng::new(u32::MAX);
        assert_eq!(r.next_u15(), 15929);
        assert_eq!(r.state(), 0xbe39e1cc);
    }
}
