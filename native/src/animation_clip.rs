//! Harry-specific ANM archive reader. Playback cadence is caller-owned.
use crate::{animation_cursor::AnimationCursor, animation_frame::Frame};
use std::num::NonZeroU32;

pub struct Clip { frames: Vec<Frame> }
impl Clip {
    pub fn cursor(&self) -> AnimationCursor {
        AnimationCursor::new(NonZeroU32::new(self.frames.len() as u32).unwrap())
    }
    pub fn frame(&self, cursor: &AnimationCursor) -> Option<&Frame> {
        self.frames.get(cursor.frame() as usize)
    }
    pub fn len(&self) -> usize { self.frames.len() }
    pub fn is_empty(&self) -> bool { self.frames.is_empty() }
}
pub fn decode_archive(mut data: &[u8]) -> Result<Vec<Clip>, &'static str> {
    let mut clips = Vec::new();
    while !data.is_empty() {
        let header = data.get(..4).ok_or("truncated clip header")?;
        let count = u32::from_le_bytes(header.try_into().unwrap()) as usize;
        data = &data[4..];
        if count == 0 || count > 65536 || count > data.len()/132 { return Err("invalid clip count"); }
        let mut frames = Vec::with_capacity(count);
        for i in 0..count {
            let index = u16::from_le_bytes([data[0],data[1]]) as usize;
            let entries = u16::from_le_bytes([data[2],data[3]]);
            if index != i || entries != 16 { return Err("invalid frame header"); }
            frames.push(Frame::decode(&data[4..132])?);
            data = &data[132..];
        }
        clips.push(Clip { frames });
    }
    if clips.is_empty() { return Err("empty archive"); }
    Ok(clips)
}
#[cfg(test)]
mod tests {
    use super::*;
    fn fixture() -> Vec<u8> {
        let mut b = 2u32.to_le_bytes().to_vec();
        for i in 0u16..2 {
            b.extend(i.to_le_bytes()); b.extend(16u16.to_le_bytes());
            for id in (0u16..15).chain([0x8000]) {
                for v in [i,0,0,id] { b.extend(v.to_le_bytes()); }
            }
        }
        b
    }
    #[test] fn playback() {
        let clips=decode_archive(&fixture()).unwrap(); let clip=&clips[0]; let mut c=clip.cursor();
        assert_eq!(clip.frame(&c).unwrap().rotations[0][0],0);
        c.advance(1); assert_eq!(clip.frame(&c).unwrap().rotations[0][0],1);
        c.advance(0); assert_eq!(c.frame(),1); c.advance(1); assert_eq!(c.frame(),0);
    }
    #[test] fn truncated() { let b=fixture(); assert!(decode_archive(&b[..b.len()-1]).is_err()); }
    #[test] fn bad_index() { let mut b=fixture(); b[4]=1; assert!(decode_archive(&b).is_err()); }
    #[test] fn multiple_clips() { let mut b=fixture(); b.extend(fixture()); assert_eq!(decode_archive(&b).unwrap().len(),2); }
}
