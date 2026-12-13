// Single network producer. Independent analog and USB consumers read the same
// stereo timeline. A stalled endpoint never consumes another endpoint's audio.
use std::sync::atomic::{
    AtomicBool, AtomicU32, AtomicU64,
    Ordering::{Acquire, Relaxed, Release},
};
pub(crate) const FRAMES: usize = 512;
pub(crate) const SHORT_FRAMES: usize = FRAMES / 2;
pub(crate) type Frame = [i16; 2];
const BLOCKS: usize = 16;
const CAPACITY: usize = BLOCKS * FRAMES;
const SLOTS: usize = CAPACITY / SHORT_FRAMES;
const FADE: usize = 64;

// Switching between immediate and delayed audio can cross opposite phases.
pub(crate) const ROUTE_FADE: i64 = 512;
pub(crate) const ROUTE_ONE: i64 = 32768;
pub(crate) fn route_gain(position: i64) -> i64 {
    if position == ROUTE_FADE {
        return ROUTE_ONE;
    }
    position * position * (3 * ROUTE_FADE - 2 * position) * ROUTE_ONE / ROUTE_FADE.pow(3)
}

pub(crate) struct ReturnBus {
    data: Box<[AtomicU32]>,
    tags: [AtomicU32; SLOTS],
    silent: [AtomicBool; SLOTS],
    trace: AtomicBool,
    lost: [AtomicU64; 2],
    low_delay: AtomicBool,
    short_blocks: AtomicBool,
    pub end: AtomicU64,
}
impl ReturnBus {
    pub fn new() -> Self {
        Self {
            data: (0..CAPACITY).map(|_| 0.into()).collect(),
            tags: std::array::from_fn(|_| 0.into()),
            silent: std::array::from_fn(|_| false.into()),
            trace: false.into(),
            lost: std::array::from_fn(|_| 0.into()),
            low_delay: false.into(),
            short_blocks: false.into(),
            end: 0.into(),
        }
    }
    pub fn trace(&self, enabled: bool) {
        for lost in &self.lost {
            lost.store(0, Relaxed);
        }
        self.trace.store(enabled, Relaxed);
    }

    pub fn tracing(&self) -> bool {
        self.trace.load(Relaxed)
    }

    pub fn underruns(&self) -> [u64; 2] {
        self.lost.each_ref().map(|n| n.load(Relaxed))
    }

    pub fn low_delay(&self, enabled: bool) {
        self.low_delay.store(enabled, Relaxed);
    }

    pub fn set_short_blocks(&self, enabled: bool) {
        self.short_blocks.store(enabled, Relaxed);
    }

    pub fn block_frames(&self) -> usize {
        if self.short_blocks.load(Relaxed) {
            SHORT_FRAMES
        } else {
            FRAMES
        }
    }

    pub fn append(&self, seq: u32, pcm: &[u8]) {
        let frames = self.block_frames();
        if !pcm.is_empty() && pcm.len() != 4 * frames {
            return;
        }
        let start = self.end.load(Relaxed);
        let slot = (start as usize / SHORT_FRAMES) % SLOTS;
        for (i, v) in pcm.chunks_exact(4).enumerate() {
            self.data[(start as usize + i) % CAPACITY]
                .store(u32::from_le_bytes([v[0], v[1], v[2], v[3]]), Relaxed);
        }
        for i in 0..frames / SHORT_FRAMES {
            self.silent[(slot + i) % SLOTS].store(pcm.is_empty(), Relaxed);
            self.tags[(slot + i) % SLOTS].store(seq, Relaxed);
        }
        self.end.store(start + frames as u64, Release);
    }
}
// Stock speaker peaks from repeated identical pad strikes, firmware 1.3.0.12.
// Interpolate the measured pot taper so wet/dry balance follows the native mix.
pub(crate) fn master_gain(cc: u8) -> f32 {
    const POINTS: [(u8, f32); 12] = [
        (0, 0.),
        (48, 1756.),
        (56, 2146.),
        (64, 2462.),
        (72, 2859.),
        (80, 3335.),
        (88, 3891.),
        (96, 4527.),
        (104, 5243.),
        (112, 6039.),
        (120, 6915.),
        (127, 7747.),
    ];
    for pair in POINTS.windows(2) {
        let [(lo, a), (hi, b)] = [pair[0], pair[1]];
        if cc <= hi {
            return (a + (b - a) * f32::from(cc - lo) / f32::from(hi - lo)) / 7747.;
        }
    }
    1.0
}
#[derive(Default)]
pub(crate) struct ReturnReader {
    run: u64,
    next: u64,
    playing: bool,
    gain: usize,
    last: Frame,
    level: f32,
    waiting_frames: u64,
    primed: bool,
}
impl ReturnReader {
    pub fn idle(&self) -> bool {
        !self.playing && self.gain == 0
    }

    pub fn dry_gain(&self) -> f32 {
        1.0 - self.gain as f32 / FADE as f32
    }

    pub fn mix(
        &mut self,
        bus: &ReturnBus,
        run: u64,
        start: u64,
        out: &mut [i32],
        channels: usize,
        target: f32,
        sink: usize,
    ) -> u32 {
        if self.run != run {
            *self = Self {
                run,
                next: start,
                level: target,
                ..Self::default()
            };
        }
        let end = bus.end.load(Acquire);
        let ahead = end.saturating_sub(self.next);
        let frames_per_block = bus.block_frames() as u64;
        let prefill = frames_per_block * 2;
        if ahead > prefill * 2 {
            self.next = end - prefill;
            self.gain = 0;
        }
        let frames = out.len() / channels;
        if !self.playing {
            let first = bus.low_delay.load(Relaxed) && !self.primed && ahead >= frames_per_block;
            // Publish one block sooner, with half a block of jitter headroom.
            if first {
                self.waiting_frames += frames as u64;
            }
            if ahead >= prefill || (first && self.waiting_frames > frames_per_block / 2) {
                self.playing = true;
                self.primed = true;
            }
        }
        let mut missed = false;
        let mut ack = 0;
        let step = (target - self.level) / out.chunks_exact(channels).len().max(1) as f32;
        let mut output = out;
        while output.len() >= channels {
            if self.playing && self.next < end {
                let pos = self.next as usize % CAPACITY;
                let block = pos / SHORT_FRAMES;
                let count = (SHORT_FRAMES - pos % SHORT_FRAMES).min(output.len() / channels);
                let (chunk, rest) = output.split_at_mut(count * channels);
                output = rest;
                ack = bus.tags[block].load(Relaxed);
                let silent = bus.silent[block].load(Relaxed);
                if silent {
                    self.last = [0; 2];
                    self.gain = (self.gain + count).min(FADE);
                    self.level = (self.level + step * count as f32).clamp(0.0, 1.0);
                } else {
                    for (data, frame) in bus.data[pos..][..count]
                        .iter()
                        .zip(chunk.chunks_exact_mut(channels))
                    {
                        let packed = data.load(Relaxed);
                        self.last = [packed as i16, (packed >> 16) as i16];
                        self.gain = (self.gain + 1).min(FADE);
                        self.level = (self.level + step).clamp(0.0, 1.0);
                        self.add(frame);
                    }
                }
                self.next += count as u64;
            } else {
                missed = self.playing;
                self.playing = false;
                for frame in output.chunks_exact_mut(channels).take(self.gain) {
                    self.level = (self.level + step).clamp(0.0, 1.0);
                    self.gain -= 1;
                    self.add(frame);
                }
                break;
            }
        }
        if missed && bus.tracing() {
            bus.lost[sink].fetch_add(1, Relaxed);
        }
        self.level = target;
        ack
    }

    fn add(&self, frame: &mut [i32]) {
        for (ch, out) in frame.iter_mut().enumerate() {
            let wet = (i32::from(self.last[ch % 2]) * self.gain as i32 / FADE as i32) << 16;
            *out = out.saturating_add((wet as f64 * self.level as f64) as i32);
        }
    }
}
// The analog write publishes the already summed wet signal. The USB monitor
// adjusts its read rate gently so the two ALSA devices can use different clocks.
const MIRROR_CAPACITY: usize = 4096;
const MIRROR_TARGET: u64 = 384;
const MASTER_MIRROR_TARGET: u64 = 320;
const ONE_FRAME: u64 = 1 << 16;
pub(crate) struct StereoMirror {
    data: Box<[AtomicU64]>,
    end: AtomicU64,
    lost: AtomicU64,
    epoch: AtomicU64,
}

impl StereoMirror {
    pub fn new() -> Self {
        Self {
            data: (0..MIRROR_CAPACITY).map(|_| 0.into()).collect(),
            end: 0.into(),
            lost: 0.into(),
            epoch: 0.into(),
        }
    }

    pub fn invalidate(&self) {
        self.epoch.store(self.end.load(Relaxed), Release);
    }

    pub fn publish(&self, wet: &[i32], channels: usize) {
        let start = self.end.load(Relaxed);
        for (i, frame) in wet.chunks_exact(channels).enumerate() {
            let word = u64::from(frame[0] as u32) | (u64::from(frame[1] as u32) << 32);
            self.data[(start as usize + i) % MIRROR_CAPACITY].store(word, Relaxed);
        }
        self.end
            .store(start + (wet.len() / channels) as u64, Release);
    }

    fn stereo(&self, frame: u64) -> [i32; 2] {
        let word = self.data[frame as usize % MIRROR_CAPACITY].load(Relaxed);
        [word as i32, (word >> 32) as i32]
    }

    pub fn underruns(&self) -> u64 {
        self.lost.load(Relaxed)
    }
}

#[derive(Default)]
pub(crate) struct MirrorRead {
    position: u64,
    increment: u64,
    proposed: usize,
    epoch: u64,
    primed: bool,
    gain: usize,
    last: [i32; 2],
}

impl MirrorRead {
    pub const fn new() -> Self {
        Self {
            position: 0,
            increment: ONE_FRAME,
            proposed: 0,
            epoch: 0,
            primed: false,
            gain: 0,
            last: [0; 2],
        }
    }

    pub fn add(&mut self, bus: &StereoMirror, output: &mut [i32], written: usize) {
        self.mix(bus, output, written, false);
    }

    pub fn replace(
        &mut self,
        bus: &StereoMirror,
        output: &mut [i32],
        written: usize,
        active: bool,
    ) {
        if active {
            self.mix(bus, output, written, true);
        } else {
            self.primed = false;
            self.fade_to_native(output);
        }
    }

    fn fade_to_native(&mut self, output: &mut [i32]) {
        for out in output.chunks_exact_mut(2).take(self.gain) {
            self.gain -= 1;
            for (sample, wet) in out.iter_mut().zip(self.last) {
                let dry = i64::from(*sample);
                *sample = (dry + (i64::from(wet) - dry) * self.gain as i64 / FADE as i64) as i32;
            }
        }
    }

    fn mix(&mut self, bus: &StereoMirror, output: &mut [i32], written: usize, replace: bool) {
        let target = if replace {
            MASTER_MIRROR_TARGET
        } else {
            MIRROR_TARGET
        };
        let epoch = bus.epoch.load(Acquire);
        if epoch != self.epoch {
            *self = Self {
                epoch,
                last: self.last,
                gain: if replace { self.gain } else { 0 },
                ..Self::new()
            };
        }
        self.position += self.increment * written.min(self.proposed) as u64;
        self.proposed = 0;
        let end = bus.end.load(Acquire);
        let mut depth = end.saturating_sub(self.position / ONE_FRAME);
        if depth >= MIRROR_CAPACITY as u64 - 2 || !self.primed {
            if end.saturating_sub(epoch) < target {
                if replace {
                    self.fade_to_native(output);
                }
                return;
            }
            self.position = (end - target) * ONE_FRAME;
            depth = target;
            self.primed = true;
            self.gain = 0;
        }
        let adjustment = (depth as i64 - target as i64) * 2;
        // Correct phase by at most 2%. Sample insertion/deletion would click.
        self.increment = (ONE_FRAME as i64 + adjustment.clamp(-1310, 1310)) as u64;
        let mut position = self.position;
        let mut frames = output.chunks_exact_mut(2);
        while let Some(out) = frames.next() {
            let base = position / ONE_FRAME;
            if base + 1 >= end {
                bus.lost.fetch_add(1, Relaxed);
                self.primed = false;
                if replace {
                    self.fade_to_native(out);
                    for tail in frames.take(self.gain) {
                        self.fade_to_native(tail);
                    }
                }
                break;
            }
            let a = bus.stereo(base);
            let b = bus.stereo(base + 1);
            let f = (position % ONE_FRAME) as i64;
            self.gain = (self.gain + 1).min(FADE);
            for (ch, sample) in out.iter_mut().enumerate() {
                let x = i64::from(a[ch]);
                let y = i64::from(b[ch]);
                let wet = x + ((y - x) * f >> 16);
                if replace {
                    self.last[ch] = wet as i32;
                    let dry = i64::from(*sample);
                    *sample = (dry + (wet - dry) * self.gain as i64 / FADE as i64) as i32;
                } else {
                    *sample = sample.saturating_add((wet * self.gain as i64 / FADE as i64) as i32);
                }
            }
            self.proposed += 1;
            position += self.increment;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn master_usb_replaces_the_native_pair_and_fades_back() {
        let bus = StereoMirror::new();
        bus.publish(&[30_000, -20_000, 1, 2].repeat(1024), 4);
        let mut reader = MirrorRead::new();
        let mut out = [10_000, -10_000].repeat(256);
        reader.replace(&bus, &mut out, 0, true);
        assert!(out[0] > 10_000 && out[0] < 30_000);
        assert_eq!(&out[510..], &[30_000, -20_000]);
        bus.invalidate();
        out.chunks_exact_mut(2)
            .for_each(|pair| pair.copy_from_slice(&[10_000, -10_000]));
        reader.replace(&bus, &mut out, 256, false);
        assert!(out[0] > 10_000 && out[0] < 30_000);
        assert_eq!(&out[510..], &[10_000, -10_000]);
    }

    #[test]
    fn short_blocks_can_reconnect_at_a_half_block_boundary() {
        let bus = ReturnBus::new();
        bus.set_short_blocks(true);
        let short = [1000i16.to_le_bytes(); SHORT_FRAMES * 2].concat();
        for seq in 1..=31 {
            bus.append(seq, &short);
        }
        let start = bus.end.load(Acquire);
        assert_eq!(start % FRAMES as u64, SHORT_FRAMES as u64);
        bus.set_short_blocks(false);
        let full = [2000i16.to_le_bytes(); FRAMES * 2].concat();
        bus.append(32, &full);
        bus.append(33, &[]);
        let mut reader = ReturnReader::default();
        let mut out = [0; FRAMES * 2];
        assert_eq!(reader.mix(&bus, 1, start, &mut out, 2, 1.0, 0), 32);
        assert_eq!(out[out.len() - 1], 2000 << 16);
        out.fill(0);
        assert_eq!(reader.mix(&bus, 1, start, &mut out, 2, 1.0, 0), 33);
        assert_eq!(out, [0; FRAMES * 2]);
    }

    #[test]
    fn usb_mirror_consumes_only_frames_accepted_by_alsa() {
        let mirror = StereoMirror::new();
        let data = (0..MIRROR_TARGET as i32)
            .flat_map(|x| [x * 100, -x * 100])
            .collect::<Vec<_>>();
        mirror.publish(&data, 2);
        let mut reader = MirrorRead::new();
        let mut out = [0; 128];
        reader.add(&mirror, &mut out, 0);
        assert!(out[32] > 0);
        assert_eq!(reader.position, 0);
        reader.add(&mirror, &mut [0; 128], 32);
        assert_eq!(reader.position, 32 * ONE_FRAME);
        mirror.invalidate();
        reader.add(&mirror, &mut out, 64);
        assert_eq!(reader.proposed, 0);
        assert_eq!(mirror.underruns(), 0);
    }

    #[test]
    fn compact_silence_replaces_a_wrapped_nonzero_block() {
        let bus = ReturnBus::new();
        let pcm = [1000i16.to_le_bytes(); FRAMES * 2].concat();
        for seq in 1..=BLOCKS {
            bus.append(seq as u32, &pcm);
        }
        let start = bus.end.load(Acquire);
        bus.append(BLOCKS as u32 + 1, &[]);
        bus.append(BLOCKS as u32 + 2, &pcm);
        let mut reader = ReturnReader::default();
        let mut output = [0; 2 * FRAMES];
        assert_eq!(
            reader.mix(&bus, 1, start, &mut output, 2, 1.0, 0),
            BLOCKS as u32 + 1
        );
        assert!(output.iter().all(|sample| *sample == 0));
        assert_eq!(reader.dry_gain(), 0.0);
        reader.mix(&bus, 1, start, &mut output, 2, 1.0, 0);
        assert_eq!(output, [1000 << 16; 2 * FRAMES]);
    }

    #[test]
    fn low_delay_starts_with_headroom_and_reprimes_after_an_underrun() {
        let bus = ReturnBus::new();
        bus.low_delay(true);
        bus.trace(true);
        bus.append(1, &[]);
        let mut reader = ReturnReader::default();
        let mut output = [0; 256];
        for _ in 0..2 {
            assert_eq!(reader.mix(&bus, 1, 0, &mut output, 2, 1.0, 0), 0);
        }
        for _ in 0..4 {
            assert_eq!(reader.mix(&bus, 1, 0, &mut output, 2, 1.0, 0), 1);
        }
        assert_eq!(reader.mix(&bus, 1, 0, &mut output, 2, 1.0, 0), 0);
        assert_eq!(bus.underruns(), [1, 0]);
        bus.append(2, &[]);
        assert_eq!(reader.mix(&bus, 1, 0, &mut output, 2, 1.0, 0), 0);
        bus.append(3, &[]);
        assert_eq!(reader.mix(&bus, 1, 0, &mut output, 2, 1.0, 0), 2);
    }

    #[test]
    fn native_monitor_drains_the_wet_tail_and_resumes_with_a_fresh_prefill() {
        let bus = ReturnBus::new();
        let mut reader = ReturnReader::default();
        let pcm = [1000i16.to_le_bytes(); FRAMES * 2].concat();
        assert!(reader.idle());
        bus.append(1, &pcm);
        bus.append(2, &pcm);
        let mut stereo = [0; FRAMES * 2];
        reader.mix(&bus, 1, 0, &mut stereo, 2, 1.0, 0);
        assert!(!reader.idle());
        assert_eq!(reader.dry_gain(), 0.0);
        reader.mix(&bus, 1, 0, &mut stereo, 2, 1.0, 0);
        reader.mix(&bus, 1, 0, &mut stereo, 2, 1.0, 0);
        assert!(reader.idle());
        assert_eq!(reader.dry_gain(), 1.0);

        let start = bus.end.load(Acquire);
        bus.append(4, &pcm);
        let mut output = [0; 256];
        reader.mix(&bus, 2, start, &mut output, 2, 1.0, 0);
        assert_eq!(output, [0; 256]);
        bus.append(5, &pcm);
        reader.mix(&bus, 2, start, &mut output, 2, 1.0, 0);
        assert!(!reader.idle());
        assert!(output[255] > 0);
    }

    #[test]
    fn analog_and_usb_read_every_frame_at_their_own_period_size() {
        let bus = ReturnBus::new();
        let mut analog = ReturnReader::default();
        let mut usb = ReturnReader::default();
        for block in 0..3 {
            let mut bytes = Vec::new();
            for i in 0..FRAMES {
                let v = (i + block * FRAMES) as i16;
                bytes.extend(v.to_le_bytes());
                bytes.extend((-v).to_le_bytes());
            }
            bus.append(block as u32 + 1, &bytes);
        }
        let mut a = vec![0; 768 * 2];
        let mut u = vec![0; 768 * 2];
        for period in a.chunks_mut(128 * 2) {
            analog.mix(&bus, 1, 0, period, 2, 1.0, 0);
        }
        for period in u.chunks_mut(24 * 2) {
            usb.mix(&bus, 1, 0, period, 2, 1.0, 0);
        }
        assert_eq!(a, u);
        assert_eq!(analog.dry_gain(), 0.0);
        assert_eq!(a[2 * 700], 700 << 16);
        let mut silence = [0; 256];
        analog.mix(&bus, 2, bus.end.load(Acquire), &mut silence, 2, 1.0, 0);
        assert_eq!(silence, [0; 256]);
    }
}
