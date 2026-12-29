//! Harry frame decoding. Flagged entries are not joint rotations.
use crate::animation_motion::displacement;
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Motion { pub direction: i16, pub vertical_raw: i16, pub magnitude: u16 }
impl Motion {
    pub fn horizontal(self, heading: i16, scale: i32, relative: bool) -> (i32,i32) {
        displacement(self.direction, heading, self.magnitude, scale, relative)
    }
}
#[derive(Debug, PartialEq, Eq)]
pub struct Frame { pub rotations: [[i16;3];15], pub motion: Motion }
impl Frame {
    pub fn decode(bytes: &[u8]) -> Result<Self, &'static str> {
        if bytes.len()!=128 { return Err("expected sixteen entries"); }
        let mut rotations = [[0;3];15];
        let mut seen = [false;15];
        let mut motion = None;
        for e in bytes.chunks_exact(8) {
            let x = i16::from_le_bytes([e[0],e[1]]);
            let y = i16::from_le_bytes([e[2],e[3]]);
            let z = u16::from_le_bytes([e[4],e[5]]);
            let target = u16::from_le_bytes([e[6],e[7]]);
            match target {
                0..=14 => { let i=target as usize; if seen[i] { return Err("duplicate joint"); } seen[i]=true; rotations[i]=[x,y,z as i16]; },
                0x8000 if motion.is_none() => motion=Some(Motion{direction:x,vertical_raw:y,magnitude:z}),
                _ => return Err("unexpected or duplicate target"),
            }
        }
        if !seen.iter().all(|v| *v) { return Err("missing joint"); }
        Ok(Self{rotations,motion:motion.ok_or("missing motion")?})
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    fn fixture()->Vec<u8> { let mut b=Vec::new(); for id in (0u16..15).chain([0x8000]) { for v in [0u16,65535,65535,id] { b.extend(v.to_le_bytes()); } } b }
    #[test] fn signed_and_unsigned() { let f=Frame::decode(&fixture()).unwrap(); assert_eq!(f.rotations[0],[0,-1,-1]); assert_eq!(f.motion.magnitude,65535); assert_eq!(f.motion.horizontal(0,4096,false),(256,0)); }
    #[test] fn duplicate() { let mut b=fixture(); b[14]=0; assert!(Frame::decode(&b).is_err()); }
    #[test] fn truncated() { assert!(Frame::decode(&fixture()[..127]).is_err()); }
}
