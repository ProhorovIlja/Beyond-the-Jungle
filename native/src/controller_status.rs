//! Scalar status branch at 0x8004ea38–0x8004eab8.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct ControllerStatus {
    pub counter: i32,
    pub state: i32,
    pub frame_increment: i32,
    pub auxiliary: i32,
    pub reconnect_flag: i32,
}
impl ControllerStatus {
    /// Returns filtered input and whether the original reconnect calls are due.
    pub fn sample(&mut self, status: u8, packed: u32) -> (u32, bool) {
        if status == 255 {
            self.counter = self.counter.wrapping_add(1);
            if self.counter < 6 { return (0, false); }
            if self.state == -1 {
                self.state = -20;
                self.frame_increment = 0;
                self.auxiliary = 0;
            }
        } else {
            self.counter = 0;
            if self.state == -20 {
                self.state = -1;
                self.frame_increment = 1;
                self.auxiliary = 0;
                self.reconnect_flag = 1;
                return (packed, true);
            }
        }
        (packed, false)
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    fn initial() -> ControllerStatus { ControllerStatus { counter: 0, state: -1, frame_increment: 2, auxiliary: 7, reconnect_flag: 0 } }
    #[test] fn sixth_sample_preserves_input_and_stops() {
        let mut s = initial();
        for _ in 0..5 { assert_eq!(s.sample(255, 42), (0, false)); assert_eq!(s.frame_increment, 2); }
        assert_eq!(s.sample(255, 42), (42, false));
        assert_eq!((s.state,s.frame_increment,s.auxiliary), (-20,0,0));
    }
    #[test] fn reconnect() {
        let mut s = initial(); s.state = -20; s.counter = 9;
        assert_eq!(s.sample(0, 42), (42,true));
        assert_eq!((s.counter,s.state,s.frame_increment,s.auxiliary,s.reconnect_flag),(0,-1,1,0,1));
        assert_eq!(s.sample(0,42),(42,false));
    }
    #[test] fn other_state_unchanged() {
        let mut s = initial(); s.state = 3; s.counter = 5;
        assert_eq!(s.sample(255,42),(42,false)); assert_eq!(s.frame_increment,2);
        assert_eq!(s.sample(0,42),(42,false)); assert_eq!(s.counter,0);
    }
    #[test] fn signed_wrap() {
        let mut s = initial(); s.counter = i32::MAX;
        assert_eq!(s.sample(255,42),(0,false)); assert_eq!(s.counter,i32::MIN);
    }
}
