//! Detail is requested separately so a pad hit never broadcasts PCM.
use serde::Serialize;
use std::sync::mpsc::SyncSender;
use std::time::Instant;

pub const MAX_SPAN: u32 = 524288;
pub struct Request {
    pub pcm: bool,
    pub session: String,
    pub sample: String,
    pub pad: u8,
    pub start: u32,
    pub end: u32,
    pub deadline: Instant,
    pub send: SyncSender<Result<Detail, &'static str>>,
}
impl Request {
    pub fn matches(&self, s: &crate::model::Snapshot) -> bool {
        s.session_id == self.session
            && (self.pcm && s.pcm_any_pad || s.selected_pad == Some(self.pad))
            && !s.stale
            && s.sample(self.pad).is_some_and(|v| {
                v.id == self.sample
                    && self.start < self.end
                    && self.end <= v.frames
                    && self.end - self.start <= MAX_SPAN
            })
    }
}
#[derive(Serialize)]
pub struct Detail {
    #[serde(skip)]
    pub pcm: Option<Vec<u8>>,
    pub start: u32,
    pub end: u32,
    pub lanes: Vec<Vec<[i16; 2]>>,
}
impl Detail {
    pub fn new(start: u32, end: u32, channels: u16) -> Self {
        let bins = (end - start).min(1024) as usize;
        Self {
            pcm: None,
            start,
            end,
            lanes: vec![vec![[i16::MAX, i16::MIN]; bins]; usize::from(channels)],
        }
    }
    pub fn for_request(r: &Request, channels: u16) -> Self {
        if !r.pcm {
            return Self::new(r.start, r.end, channels);
        }
        Self {
            start: r.start,
            end: r.end,
            lanes: vec![],
            pcm: Some(Vec::with_capacity(
                (r.end - r.start) as usize * channels as usize * 2,
            )),
        }
    }
    pub fn push(&mut self, first: u32, audio: impl Iterator<Item = f32>) {
        if let Some(pcm) = &mut self.pcm {
            for v in audio {
                pcm.extend_from_slice(&((v.clamp(-1., 1.) * 32767.).round() as i16).to_le_bytes());
            }
            return;
        }
        let channels = self.lanes.len();
        let bins = self.lanes[0].len();
        for (i, v) in audio.enumerate() {
            let frame = first as usize + i / channels;
            let bin = frame * bins / (self.end - self.start) as usize;
            let value = (v.clamp(-1., 1.) * 32767.).round() as i16;
            let pair = &mut self.lanes[i % channels][bin];
            pair[0] = pair[0].min(value);
            pair[1] = pair[1].max(value);
        }
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn isolated_stereo_frames_and_transients() {
        let mut d = Detail::new(20, 22, 2);
        d.push(0, [1., -1.].into_iter());
        d.push(1, [0., 0.5].into_iter());
        assert_eq!(d.lanes[0], [[32767, 32767], [0, 0]]);
        assert_eq!(d.lanes[1], [[-32767, -32767], [16384, 16384]]);
        let mut wide = Detail::new(0, 4096, 1);
        wide.push(0, (0..4096).map(|i| if i == 3 { 1. } else { 0. }));
        assert_eq!(wide.lanes[0][0], [0, 32767]);
    }
}
