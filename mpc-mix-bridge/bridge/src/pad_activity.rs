use std::sync::atomic::{AtomicU64, Ordering::Relaxed};

const PADS_PER_BANK: usize = 16;
pub(crate) const BANKS: usize = crate::PAD_COUNT / PADS_PER_BANK;
const BUCKET_MS: u64 = 110;
const LEASE_FRAMES: u64 = 44_100 * 2;

pub(crate) struct PadActivity {
    through: AtomicU64,
    banks: [AtomicU64; BANKS],
    peaks: [[AtomicU64; 2]; crate::PAD_COUNT],
}

impl PadActivity {
    pub const fn new() -> Self {
        Self {
            through: AtomicU64::new(0),
            banks: [const { AtomicU64::new(0) }; BANKS],
            peaks: [const { [const { AtomicU64::new(0) }; 2] }; crate::PAD_COUNT],
        }
    }

    pub fn enabled(&self, frame: u64) -> bool {
        frame < self.through.load(Relaxed)
    }

    pub fn watches(&self, index: usize, frame: u64) -> bool {
        frame < self.banks[index / PADS_PER_BANK].load(Relaxed)
    }

    pub fn clear(&self, index: usize) {
        for peak in &self.peaks[index] {
            peak.store(0, Relaxed);
        }
    }

    pub fn add(&self, index: usize, peak: u16, time_ms: u64) {
        if peak > 0 {
            // Keep the loudest call in each epoch without consuming it on HTTP reads.
            let epoch = time_ms / BUCKET_MS;
            self.peaks[index][epoch as usize % 2]
                .fetch_max((epoch << 16) | u64::from(peak), Relaxed);
        }
    }

    pub fn read(&self, bank: usize, frame: u64, time_ms: u64) -> [u16; PADS_PER_BANK] {
        let deadline = frame.saturating_add(LEASE_FRAMES);
        self.banks[bank].fetch_max(deadline, Relaxed);
        self.through.fetch_max(deadline, Relaxed);
        let epoch = time_ms / BUCKET_MS;
        std::array::from_fn(|pad| {
            self.peaks[bank * PADS_PER_BANK + pad]
                .iter()
                .filter_map(|peak| {
                    let packed = peak.load(Relaxed);
                    (epoch.saturating_sub(packed >> 16) <= 1).then_some(packed as u16)
                })
                .max()
                .unwrap_or(0)
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn keeps_short_peaks_for_every_reader_then_expires() {
        let activity = PadActivity::new();
        assert!(!activity.enabled(10));
        assert_eq!(activity.read(1, 10, 0), [0; 16]);
        assert!(activity.enabled(10));
        assert!(!activity.watches(3, 10));
        assert!(activity.watches(19, 10));
        assert!(!activity.enabled(10 + LEASE_FRAMES));
        activity.add(19, 450, 108);
        activity.add(19, 80, 109);
        activity.add(19, 120, 111);
        activity.add(20, 360, 115);
        assert_eq!(&activity.read(1, 10, 120)[3..5], &[450, 360]);
        assert_eq!(&activity.read(1, 10, 120)[3..5], &[450, 360]);
        assert_eq!(&activity.read(1, 10, 220)[3..5], &[120, 360]);
        activity.clear(20);
        assert_eq!(&activity.read(1, 10, 220)[3..5], &[120, 0]);
        assert_eq!(activity.read(1, 10, 330), [0; 16]);
    }
}
