use serde::Deserialize;
use std::sync::{
    Mutex,
    atomic::{AtomicU64, Ordering::SeqCst},
};

const LEASE_MS: u64 = 4500;

#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub(crate) struct Request {
    pub session_id: String,
    pub owner: String,
    pub pads: Vec<usize>,
}

pub(crate) struct MixerSolo {
    owner: Mutex<String>,
    version: AtomicU64,
    masks: [AtomicU64; 2],
    expires: AtomicU64,
}

impl MixerSolo {
    pub const fn new() -> Self {
        Self {
            owner: Mutex::new(String::new()),
            version: AtomicU64::new(0),
            masks: [const { AtomicU64::new(0) }; 2],
            expires: AtomicU64::new(0),
        }
    }

    pub fn update(&self, request: Request, now: u64) -> Result<(), u16> {
        if request.owner.is_empty()
            || request.owner.len() > 64
            || !request
                .owner
                .bytes()
                .all(|c| c.is_ascii_alphanumeric() || c == b'-')
            || request.pads.len() > crate::PAD_COUNT
        {
            return Err(400);
        }
        let mut masks = [0u64; 2];
        for &pad in &request.pads {
            if pad >= crate::PAD_COUNT {
                return Err(400);
            }
            masks[pad / 64] |= 1 << (pad % 64);
        }
        let mut owner = self.owner.lock().map_err(|_| 503u16)?;
        if self.expires.load(SeqCst) > now && *owner != request.owner {
            return Err(409);
        }
        *owner = request.owner;
        self.version.fetch_add(1, SeqCst);
        for (value, mask) in self.masks.iter().zip(masks) {
            value.store(mask, SeqCst);
        }
        self.expires.store(
            if request.pads.is_empty() {
                0
            } else {
                now + LEASE_MS
            },
            SeqCst,
        );
        self.version.fetch_add(1, SeqCst);
        Ok(())
    }

    pub fn audible_pads(&self, now: impl FnOnce() -> u64) -> Option<[u64; 2]> {
        let version = self.version.load(SeqCst);
        let expires = self.expires.load(SeqCst);
        if version & 1 != 0 || expires == 0 || expires <= now() {
            return None;
        }
        let masks = self.masks.each_ref().map(|mask| mask.load(SeqCst));
        (self.version.load(SeqCst) == version).then_some(masks)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn request(owner: &str, pads: &[usize]) -> Request {
        Request {
            session_id: "boot".into(),
            owner: owner.into(),
            pads: pads.to_vec(),
        }
    }

    #[test]
    fn solo_spans_banks_and_releases_on_clear_or_disconnect() {
        let solo = MixerSolo::new();
        assert_eq!(solo.audible_pads(|| 0), None);
        solo.update(request("ipad", &[0, 63, 64, 127]), 1).unwrap();
        assert_eq!(solo.audible_pads(|| 2), Some([1 | (1 << 63); 2]));
        assert_eq!(solo.update(request("phone", &[1]), 2), Err(409));
        assert_eq!(solo.update(request("ipad", &[128]), 2), Err(400));
        solo.update(request("ipad", &[16]), 1000).unwrap();
        assert_eq!(solo.audible_pads(|| 4501), Some([1 << 16, 0]));
        assert_eq!(solo.audible_pads(|| 5500), None);
        solo.update(request("phone", &[8]), 5500).unwrap();
        solo.update(request("phone", &[]), 5501).unwrap();
        assert_eq!(solo.audible_pads(|| 5502), None);
    }
}
