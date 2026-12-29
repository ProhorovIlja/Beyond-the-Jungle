//! Candidate fixed-point ANM horizontal displacement (research 291).
//! Coordinates, caller timing and scale semantics remain unverified.
fn sin_fixed(angle: i32) -> i32 {
    ((angle.rem_euclid(4096) as f64 * std::f64::consts::TAU / 4096.0).sin() * 4096.0).round() as i32
}
fn axis(trig: i32, magnitude: u16, scale: i32, shift: u32) -> i32 {
    let product = trig.wrapping_mul(i32::from(magnitude));
    let rounded = (product >> 20) + i32::from(product & 0x80000 != 0);
    rounded.wrapping_mul(scale) >> shift
}
/// Returns candidate horizontal offsets, not an absolute position.
pub fn displacement(direction: i16, heading: i16, magnitude: u16, scale: i32, reference_relative: bool) -> (i32, i32) {
    let angle = i32::from(direction) + i32::from(heading);
    let shift = if reference_relative { 11 } else { 12 };
    (axis(sin_fixed(angle + 1024), magnitude, scale, shift), axis(sin_fixed(angle), magnitude, scale, shift))
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn cardinal() {
        for (a, expected) in [(0,(16,0)),(1024,(0,16)),(2048,(-16,0)),(3072,(0,-16))] {
            assert_eq!(displacement(a,0,4096,4096,false),expected);
        }
    }
    #[test] fn heading_and_reference() {
        assert_eq!(displacement(-1024,2048,4096,4096,true),(0,32));
    }
    #[test] fn unsigned_magnitude() {
        assert_eq!(displacement(0,0,65535,4096,false),(256,0));
    }
    #[test] fn signed_rounding() {
        assert_eq!(axis(4096,128,4096,12),1);
        assert_eq!(axis(-4096,128,4096,12),0);
        assert_eq!(axis(-4096,129,4096,12),-1);
    }
    #[test] fn zero_magnitude() {
        assert_eq!(displacement(1234,-222,0,i32::MAX,false),(0,0));
    }
}
