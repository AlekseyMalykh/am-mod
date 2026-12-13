use crate::model::{ChopTarget, Slice, Snapshot};
use serde::{Deserialize, Serialize};
use std::sync::mpsc::SyncSender;
use std::time::Instant;

// Coordinates use the stock layer display. The last addressable frame is frames - 1.
#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Points {
    pub start: u32,
    pub end: u32,
    pub loop_start: u32,
    pub looping: bool,
}

impl Points {
    pub fn valid(self, frames: u32) -> bool {
        self.start <= self.loop_start && self.loop_start <= self.end && self.end < frames
    }
}

#[derive(Clone, Copy, Debug, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum Handle {
    Start,
    End,
    LoopStart,
}

#[derive(Deserialize)]
#[serde(tag = "action", rename_all = "camelCase", deny_unknown_fields)]
pub enum Edit {
    Move {
        handle: Handle,
        frame: u32,
        expected: Points,
    },
    Loop {
        enabled: bool,
        expected: Points,
    },
    Extract {
        index: u8,
        range: Slice,
        revision: u64,
    },
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub struct Request {
    pub target: ChopTarget,
    pub edit: Edit,
}

impl Request {
    pub fn accepts(&self, state: &Snapshot) -> bool {
        if state.stale || !state.marker_editing || !self.target.matches(state) {
            return false;
        }
        let Some(sample) = state.selected_pad.and_then(|pad| state.sample(pad)) else {
            return false;
        };
        let Some(points) = sample.sample_points else {
            return false;
        };
        match &self.edit {
            Edit::Move {
                handle,
                frame,
                expected,
            } => {
                *expected == points
                    && !state.chop_mode
                    && match handle {
                        Handle::Start => *frame < points.end,
                        Handle::End => *frame > points.start && *frame < sample.frames,
                        Handle::LoopStart => (points.start..points.end).contains(frame),
                    }
            }
            Edit::Loop { expected, .. } => !state.chop_mode && *expected == points,
            Edit::Extract {
                index,
                range,
                revision,
            } => {
                state.chop_mode
                    && state.selected_slice == Some(*index)
                    && sample.slices.get(usize::from(*index)) == Some(range)
                    && state.revision == *revision
                    && state.empty_slots.contains(&Some(true))
            }
        }
    }
}
pub type Result = std::result::Result<Option<u8>, &'static str>;
pub struct Job {
    pub request: Request,
    pub deadline: Instant,
    pub reply: SyncSender<Result>,
}
