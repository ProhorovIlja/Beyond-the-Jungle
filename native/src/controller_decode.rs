//! Packed active-low controller bytes, Level 01 at 0x8004e9e4.
/// Each pair is in buffer order (offsets +2, +3 from status).
/// Status handling is separate from this pure conversion.
pub fn decode(primary: [u8; 2], secondary: [u8; 2]) -> u32 {
    !u32::from_be_bytes([secondary[1], secondary[0], primary[0], primary[1]])
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test] fn released() { assert_eq!(decode([255; 2], [255; 2]), 0); }
    #[test] fn all_pressed() { assert_eq!(decode([0; 2], [0; 2]), u32::MAX); }
    #[test] fn byte_order() { assert_eq!(decode([0x12, 0x34], [0x56, 0x78]), 0x87a9edcb); }
    #[test] fn secondary_address_shifts() {
        assert_eq!(decode([255; 2], [254, 255]), 0x00010000);
        assert_eq!(decode([255; 2], [255, 254]), 0x01000000);
    }
    #[test] fn every_bit() {
        for bit in 0..32 {
            let b = (!(1u32 << bit)).to_be_bytes();
            assert_eq!(decode([b[2], b[3]], [b[1], b[0]]), 1u32 << bit);
        }
    }
}
