use godot::prelude::*;
use btj_core::{Simulation, Presentation, animation_clip::{Clip, decode_archive}, animation_cursor::AnimationCursor};

struct BtjExtension;
#[gdextension]
unsafe impl ExtensionLibrary for BtjExtension {}

#[derive(GodotClass)]
#[class(base=RefCounted)]
struct BtjSession {
    simulation: Simulation,
    clips: Vec<Clip>,
    playback: Option<(usize, AnimationCursor)>,
    presentation: Presentation,
    base: Base<RefCounted>,
}

#[godot_api]
impl IRefCounted for BtjSession {
    fn init(base: Base<RefCounted>) -> Self {
        Self { clips: Vec::new(), playback: None, simulation: Simulation::default(), presentation: Presentation::Classic, base }
    }
}

#[godot_api]
impl BtjSession {
    /// Replace the archive only after successful decoding.
    #[func]
    fn load_animation_archive(&mut self, bytes: PackedByteArray) -> bool {
        let Ok(clips) = decode_archive(bytes.as_slice()) else { return false; };
        self.clips = clips;
        self.playback = None;
        true
    }
    #[func]
    fn animation_clip_count(&self) -> i64 { self.clips.len() as i64 }
    #[func]
    fn select_animation(&mut self, index: i64) -> bool {
        let Ok(index) = usize::try_from(index) else { return false; };
        let Some(clip) = self.clips.get(index) else { return false; };
        self.playback = Some((index, clip.cursor()));
        true
    }
    #[func]
    fn animation_frame_index(&self) -> i64 {
        self.playback.as_ref().map_or(-1, |(_, cursor)| i64::from(cursor.frame()))
    }
    #[func]
    fn advance_animation(&mut self, increment: i64) -> bool {
        let Ok(increment) = u32::try_from(increment) else { return false; };
        let Some((_, cursor)) = self.playback.as_mut() else { return false; };
        cursor.advance(increment);
        true
    }
    /// Horizontal root motion of the currently selected retail frame.
    /// Returns two original-coordinate components, without applying collision.
    /// Empty result indicates invalid heading/scale or missing playback.
    #[func]
    fn animation_horizontal_motion(&self, heading: i64, scale: i64, relative: bool) -> PackedInt32Array {
        let mut result = PackedInt32Array::new();
        let (Ok(heading), Ok(scale)) = (i16::try_from(heading), i32::try_from(scale)) else { return result; };
        if let Some((index, cursor)) = self.playback.as_ref() {
            if let Some(frame) = self.clips[*index].frame(cursor) {
                let (x, z) = frame.motion.horizontal(heading, scale, relative);
                result.push(x);
                result.push(z);
            }
        }
        result
    }
    /// Raw angles, flattened by joint ID; empty when no clip is selected.
    #[func]
    fn animation_rotations(&self) -> PackedInt32Array {
        let mut result = PackedInt32Array::new();
        if let Some((index, cursor)) = self.playback.as_ref() {
            if let Some(frame) = self.clips[*index].frame(cursor) {
                for joint in frame.rotations { for angle in joint { result.push(i32::from(angle)); } }
            }
        }
        result
    }
    #[func]
    fn step(&mut self) { self.simulation.step(); }
    /// Reject invalid masks without advancing simulation.
    #[func]
    fn step_with_input(&mut self, held: i64) -> bool {
        let Ok(mask) = u16::try_from(held) else { return false; };
        self.simulation.step_with_input(mask);
        true
    }
    /// Experimental recovered subpath, not the general gameplay update.
    /// Requires both possible destination clips before mutating simulation.
    /// Returns -1 for invalid arguments/archive, 0 unchanged, 1 transition,
    /// 2 unresolved. The caller must establish the original branch context.
    #[func]
    fn step_recovered_state_zero(&mut self, held: i64, e4: i64, e8: i64, dc: i64, mode: i64) -> i64 {
        let (Ok(held), Ok(e4), Ok(e8), Ok(dc), Ok(mode)) = (
            u16::try_from(held), u16::try_from(e4), u16::try_from(e8),
            u16::try_from(dc), i32::try_from(mode)
        ) else { return -1; };
        if self.clips.len() <= 18 { return -1; }
        match self.simulation.step_state_zero(held, e4, e8, dc, mode) {
            btj_core::state_zero_input::Transition::ResetTo(index) => {
                let index = index as usize;
                self.playback = Some((index, self.clips[index].cursor()));
                1
            }
            btj_core::state_zero_input::Transition::Unchanged => 0,
            btj_core::state_zero_input::Transition::Unresolved => 2,
        }
    }
    #[func]
    fn active_animation_index(&self) -> i64 {
        self.playback.as_ref().map_or(-1, |(index, _)| *index as i64)
    }
    #[func]
    fn input_held(&self) -> i64 { i64::from(self.simulation.input().held) }
    #[func]
    fn input_pressed(&self) -> i64 { i64::from(self.simulation.input().pressed) }
    #[func]
    fn input_released(&self) -> i64 { i64::from(self.simulation.input().released) }
    #[func]
    fn tick(&self) -> i64 { self.simulation.tick().min(i64::MAX as u64) as i64 }
    #[func]
    fn set_remastered(&mut self, enabled: bool) {
        self.presentation = if enabled { Presentation::Remastered } else { Presentation::Classic };
    }
    #[func]
    fn is_remastered(&self) -> bool { self.presentation == Presentation::Remastered }
}
