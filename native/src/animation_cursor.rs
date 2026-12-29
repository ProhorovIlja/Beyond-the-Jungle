//! Candidate frame progression from research 294/295; cadence is caller-owned.
use std::num::NonZeroU32;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct AnimationCursor {
    count: NonZeroU32,
    frame: u32,
}
impl AnimationCursor {
    pub fn new(count: NonZeroU32) -> Self { Self { count, frame: 0 } }
    pub fn frame(&self) -> u32 { self.frame }
    /// Advance after applying the current frame. Overshoot resets to zero.
    pub fn advance(&mut self, increment: u32) {
        let next = u64::from(self.frame) + u64::from(increment);
        self.frame = if next < u64::from(self.count.get()) { next as u32 } else { 0 };
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    fn cursor(n: u32) -> AnimationCursor { AnimationCursor::new(NonZeroU32::new(n).unwrap()) }
    #[test] fn pause() { let mut c = cursor(4); c.advance(1); c.advance(0); assert_eq!(c.frame(), 1); }
    #[test] fn boundary() { let mut c = cursor(4); c.advance(3); c.advance(1); assert_eq!(c.frame(), 0); }
    #[test] fn overshoot_not_modulo() { let mut c = cursor(4); c.advance(6); assert_eq!(c.frame(), 0); }
    #[test] fn large_increment() { let mut c = cursor(4); c.advance(3); c.advance(u32::MAX); assert_eq!(c.frame(), 0); }
}
