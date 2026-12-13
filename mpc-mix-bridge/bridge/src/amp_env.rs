use serde::{Deserialize, Serialize};

#[derive(Clone, Copy, Debug, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct AmpEnv {
    pub attack: u8,
    pub decay: u8,
    pub release: u8,
    pub velocity: u8,
    pub note_on: bool,
    pub decay_from_end: Option<bool>,
}

#[derive(Clone, Copy, Deserialize)]
#[serde(rename_all = "camelCase")]
pub enum Parameter {
    Attack,
    Decay,
    Release,
    Velocity,
    DecayFromEnd,
}

#[derive(Clone, Copy, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Edit {
    pub parameter: Parameter,
    pub value: u8,
    pub expected: u8,
}

impl Edit {
    pub fn valid(self) -> bool {
        let limit = if matches!(self.parameter, Parameter::DecayFromEnd) {
            1
        } else {
            127
        };
        self.value <= limit && self.expected <= limit
    }
    pub fn current(self, env: AmpEnv) -> Option<u8> {
        match self.parameter {
            Parameter::Attack => Some(env.attack),
            Parameter::Decay if !env.note_on => Some(env.decay),
            Parameter::Release if env.note_on => Some(env.release),
            Parameter::Velocity => Some(env.velocity),
            Parameter::DecayFromEnd if !env.note_on => env.decay_from_end.map(u8::from),
            _ => None,
        }
    }
}

#[cfg(all(
    feature = "sd-chop-editor",
    target_os = "linux",
    target_arch = "aarch64"
))]
pub mod stock {
    use super::*;
    use mpc_sample_sdk::{image, platform::control};

    // Stock Sample-page control readouts, verified against the panel controls on 1.3.0.12.
    pub fn read(page: usize) -> Option<AmpEnv> {
        if cfg!(feature = "firmware-1-4") || !crate::pad_audio::ready() {
            return None;
        }
        let visible = |offset: usize| unsafe {
            image::int_of_pointer(image::base() + 0x112fd50, page + offset) != 0
        };
        let shifted_direction = mpc_sample_sdk::event::shift() && visible(0x5a18);
        if !visible(0x5028) && !shifted_direction {
            return None;
        }
        let value = |offset| {
            let v = f32::from_bits(image::read_u32(page + offset)?);
            (0.0..=1.0).contains(&v).then(|| (v * 127.0).round() as u8)
        };
        let mut mode = [0u8];
        if !image::read(page + 0x1760, &mut mode) || mode[0] > 1 {
            return None;
        }
        Some(AmpEnv {
            attack: value(0x51dc)?,
            decay: value(0x552c)?,
            release: value(0x587c)?,
            velocity: value(0x5f1c)?,
            note_on: mode[0] == 1,
            // Only the visible shifted control has a confirmed direction readout.
            decay_from_end: if mode[0] == 0 && shifted_direction {
                match value(0x5bcc) {
                    Some(0) => Some(false),
                    Some(127) => Some(true),
                    _ => None,
                }
            } else {
                None
            },
        })
    }
    // Called only on the owning Sample page after rechecking pad, sample and expected value.
    pub fn apply(pad: u8, edit: Edit) -> bool {
        if control::surface() == 0 || control::control() == 0 || control::original().is_none() {
            return false;
        }
        let (op, scale) = match edit.parameter {
            Parameter::Attack => (0x207, 127.),
            Parameter::Decay => (0x208, 127.),
            Parameter::Release => (0x209, 127.),
            Parameter::Velocity => (0x446, 127.),
            Parameter::DecayFromEnd => (0x212, 1.),
        };
        unsafe {
            let _ = control::set(i32::from(pad), op, f32::from(edit.value) / scale);
        }
        true
    }
}
