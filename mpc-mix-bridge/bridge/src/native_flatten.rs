use crate::model::{ChopTarget, Snapshot};
use std::sync::mpsc::SyncSender;
use std::time::Instant;

pub const MAX_BYTES: usize = 32 << 20;
pub struct Job {
    pub target: ChopTarget,
    pub pcm: Vec<f32>,
    pub deadline: Instant,
    pub reply: SyncSender<Result<String, String>>,
}

pub fn accepts(target: &ChopTarget, state: &Snapshot) -> bool {
    !state.stale && !state.chop_mode && !state.read_only && target.matches(state)
}

pub fn decode(bytes: &[u8]) -> Option<Vec<f32>> {
    let len = bytes.len();
    let word = |at: usize| u32::from_le_bytes(bytes[at..at + 4].try_into().unwrap());
    if !(52..=MAX_BYTES).contains(&len)
        || bytes.get(..4)? != b"RIFF"
        || bytes.get(8..16)? != b"WAVEfmt "
        || bytes.get(20..24)? != [1, 0, 2, 0]
        || bytes.get(32..36)? != [4, 0, 16, 0]
        || bytes.get(36..40)? != b"data"
        || word(4) as usize != len - 8
        || word(16) != 16
        || word(24) != 44_100
        || word(28) != 176_400
        || word(40) as usize != len - 44
        || !(len - 44).is_multiple_of(4)
    {
        return None;
    }
    Some(
        bytes[44..]
            .chunks_exact(2)
            .map(|pair| f32::from(i16::from_le_bytes([pair[0], pair[1]])) / 32768.0)
            .collect(),
    )
}
