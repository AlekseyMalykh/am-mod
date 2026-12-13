// A live insert plays on the MPC sample clock. Both paths use the same source
// frames, including when a whole packet arrives after its playback deadline.
use crate::returns::{FRAMES, Frame, ROUTE_FADE, ROUTE_ONE, route_gain};
use std::sync::Mutex;

type Block = [Frame; FRAMES];
const SLOTS: usize = 8;
const FADE: i64 = 64;
const UNITY: u32 = 32768;

struct Wet {
    start: u64,
    seq: u32,
    gain: [u16; 2],
    pcm: Block,
}

pub(crate) struct PadReturns([Mutex<Wet>; SLOTS]);

impl PadReturns {
    pub fn new() -> Self {
        Self(std::array::from_fn(|_| {
            Mutex::new(Wet {
                start: u64::MAX,
                seq: 0,
                gain: [0; 2],
                pcm: [[0; 2]; FRAMES],
            })
        }))
    }

    pub fn publish(&self, start: u64, seq: u32, gain: u32, bytes: &[u8], frames: usize) {
        let mut slot = self.0[index(start, frames)]
            .lock()
            .unwrap_or_else(|e| e.into_inner());
        slot.start = start;
        slot.seq = seq;
        slot.gain = [gain as u16, (gain >> 16) as u16];
        if bytes.is_empty() {
            slot.pcm[..frames].fill([0; 2]);
        } else {
            for (pair, raw) in slot.pcm[..frames].iter_mut().zip(bytes.chunks_exact(4)) {
                *pair = [
                    i16::from_le_bytes([raw[0], raw[1]]),
                    i16::from_le_bytes([raw[2], raw[3]]),
                ];
            }
        }
    }
}

fn index(start: u64, frames: usize) -> usize {
    (start / frames as u64) as usize % SLOTS
}

pub(crate) struct PadPlayout {
    dry: Box<[(u64, Block)]>,
    phase: u64,
    active: bool,
    quiet_frames: usize,
    waiting: usize,
    wet: Block,
    have_wet: bool,
    gain: [u16; 2],
    delta: [i32; 2],
    effect: i64,
    path: i64,
    level: f32,
}

impl PadPlayout {
    pub fn new() -> Self {
        Self {
            dry: (0..SLOTS).map(|_| (u64::MAX, [[0; 2]; FRAMES])).collect(),
            phase: 0,
            active: false,
            quiet_frames: 0,
            waiting: 0,
            wet: [[0; 2]; FRAMES],
            have_wet: false,
            gain: [0; 2],
            delta: [0; 2],
            effect: 0,
            path: 0,
            level: 0.0,
        }
    }

    pub fn reset(&mut self) {
        for slot in &mut self.dry {
            slot.0 = u64::MAX;
        }
        self.active = false;
        self.quiet_frames = 0;
        self.waiting = 0;
        self.have_wet = false;
        self.path = 0;
        self.effect = 0;
        self.gain = [0; 2];
        self.delta = [0; 2];
    }

    pub fn capture(&mut self, start: u64, offset: usize, pcm: &[Frame], frames: usize) {
        if !self.active {
            let last_signal = pcm
                .iter()
                .rposition(|f| f.iter().any(|v| v.unsigned_abs() > 64));
            self.quiet_frames = last_signal.map_or_else(
                || self.quiet_frames.saturating_add(pcm.len()),
                |i| pcm.len() - 1 - i,
            );
        }
        self.phase = start % frames as u64;
        let slot = &mut self.dry[index(start, frames)];
        slot.0 = start;
        slot.1[offset..offset + pcm.len()].copy_from_slice(pcm);
    }

    pub fn native_gain(&self) -> f32 {
        1.0 - route_gain(self.path) as f32 / ROUTE_ONE as f32
    }

    pub fn mix(
        &mut self,
        bus: &PadReturns,
        frame: u64,
        frames: usize,
        blocks: u64,
        native_monitor: bool,
        out: &mut [i32],
        channels: usize,
        target: f32,
    ) -> (u32, u32) {
        let native = ROUTE_ONE - route_gain(self.path); // Stock already mixed this gain for the whole callback.
        let mut ack = 0;
        let mut misses = 0;
        if native_monitor && !self.active {
            return (0, 0);
        }
        if !self.active {
            self.level = target;
        }
        let step = (target - self.level) / (out.len() / channels).max(1) as f32;
        for (i, output) in out.chunks_exact_mut(channels).enumerate() {
            self.level += step;
            let Some(at) = (frame + i as u64).checked_sub(frames as u64 * blocks + self.phase)
            else {
                continue;
            };
            let offset = (at % frames as u64) as usize;
            let start = at + self.phase - offset as u64;
            let slot = index(start, frames);
            if offset == 0 && !native_monitor {
                let returned = bus.0[slot].try_lock().ok();
                self.have_wet = returned.as_ref().is_some_and(|r| r.start == start);
                if let Some(r) = returned.filter(|r| r.start == start) {
                    self.wet[..frames].copy_from_slice(&r.pcm[..frames]);
                    self.gain = r.gain;
                    // Prefer the gap between notes; on a sustained sound the handover
                    // has a bounded start time and a smooth envelope.
                    if !self.active {
                        self.active =
                            self.quiet_frames >= blocks as usize * frames || self.waiting >= 1024;
                        self.waiting += frames;
                    }
                    if self.active {
                        ack = r.seq;
                    }
                } else if self.active {
                    misses += 1;
                }
            }
            if !self.active {
                continue;
            }
            if native_monitor {
                self.path = (self.path - 1).max(0);
                self.have_wet = false;
            } else {
                self.path = (self.path + 1).min(ROUTE_FADE);
            }
            self.effect = if self.have_wet {
                (self.effect + 1).min(FADE)
            } else {
                (self.effect - 1).max(0)
            };
            let dry = if self.dry[slot].0 == start {
                self.dry[slot].1[offset]
            } else {
                [0; 2]
            };
            let path = route_gain(self.path);
            let native_correction = ROUTE_ONE - path - native;
            let current = if native_correction != 0 {
                let live = start + blocks * frames as u64;
                let source = &self.dry[index(live, frames)];
                if source.0 == live {
                    source.1[offset]
                } else {
                    [0; 2]
                }
            } else {
                [0; 2]
            };
            let mut pair = [0i32; 2];
            for ch in 0..2 {
                let dry = i32::from(dry[ch]) * i32::from(self.gain[ch]) / UNITY as i32;
                if self.have_wet {
                    self.delta[ch] = i32::from(self.wet[offset][ch]) - dry;
                }
                let sample = i64::from(dry) + i64::from(self.delta[ch]) * self.effect / FADE;
                pair[ch] = (((sample * path + i64::from(current[ch]) * native_correction) * 65536
                    / ROUTE_ONE) as f64
                    * f64::from(self.level)) as i32;
            }
            for (ch, sample) in output.iter_mut().enumerate() {
                *sample = sample.saturating_add(pair[ch % 2]);
            }
        }
        if native_monitor && self.path == 0 {
            self.active = false;
            self.effect = 0;
            self.quiet_frames = 0;
            self.waiting = 0;
        }
        self.level = target;
        (ack, misses)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn first_insert_on_a_sustained_opposite_phase_signal_has_no_level_step() {
        let frames = 256;
        let bus = PadReturns::new();
        let mut player = PadPlayout::new();
        let dry = 12000i32 << 16;
        let wet = (-12000i16).to_le_bytes().repeat(2 * frames);
        let mut last = dry;
        let mut largest_step = 0i64;
        for block in 0..16 {
            let start = (block * frames) as u64;
            bus.publish(start, block as u32 + 1, 0x8000_8000, &wet, frames);
            for i in (0..frames).step_by(128) {
                player.capture(start, i, &[[12000; 2]; 128], frames);
                let mut output = [(dry as f32 * player.native_gain()) as i32; 256];
                player.mix(
                    &bus,
                    start + i as u64,
                    frames,
                    3,
                    false,
                    &mut output,
                    2,
                    1.0,
                );
                for pair in output.chunks_exact(2) {
                    largest_step = largest_step.max((i64::from(pair[0]) - i64::from(last)).abs());
                    last = pair[0];
                }
            }
        }
        assert_eq!(last, -dry);
        assert!(
            largest_step < 80 << 16,
            "first-enable step was {} counts",
            largest_step >> 16
        );
    }

    #[test]
    fn recording_switches_between_native_and_processed_without_doubling() {
        let bus = PadReturns::new();
        let mut player = PadPlayout::new();
        let frames = 512;
        let native_sample = 4000i32 << 16;
        let processed_sample = 1000i32 << 16;
        let wet = 1000i16.to_le_bytes().repeat(2 * frames);
        for n in 0..24 {
            let start = (n * frames) as u64;
            let direct = n < 4 || (12..15).contains(&n);
            if !direct {
                bus.publish(start, n as u32 + 1, 0x8000_8000, &wet, frames);
            }
            for i in (0..frames).step_by(128) {
                player.capture(start, i, &[[4000; 2]; 128], frames);
                let mut out = [(native_sample as f32 * player.native_gain()) as i32; 256];
                let (_, misses) =
                    player.mix(&bus, start + i as u64, frames, 2, direct, &mut out, 2, 1.0);
                assert!(
                    out.iter()
                        .all(|sample| (processed_sample..=native_sample).contains(sample))
                );
                if direct {
                    assert_eq!(misses, 0);
                    if i + 128 == frames {
                        assert_eq!(out[255], native_sample);
                    }
                } else if (n == 11 || n == 23) && i + 128 == frames {
                    assert_eq!(out[255], processed_sample);
                }
            }
        }
    }

    #[test]
    fn restarted_sender_keeps_attenuation_and_pan_across_many_missing_returns() {
        for frames in [256, 512] {
            let bus = PadReturns::new();
            let mut player = PadPlayout::new();
            let source = [16_000i16, 12_000i16];
            let wet = [4000i16, 0].map(i16::to_le_bytes).concat().repeat(frames);
            for n in 0..250 {
                let start = (n * frames) as u64;
                if n < 12 || n >= 225 {
                    let sequence = if n < 12 { n + 1 } else { n - 224 };
                    bus.publish(start, sequence as u32, 8192, &wet, frames);
                }
                for offset in (0..frames).step_by(128) {
                    player.capture(start, offset, &[source; 128], frames);
                    let mut out = [0; 256];
                    for pair in out.chunks_exact_mut(2) {
                        pair.copy_from_slice(
                            &source.map(|s| {
                                ((i32::from(s) << 16) as f32 * player.native_gain()) as i32
                            }),
                        );
                    }
                    player.mix(
                        &bus,
                        start + offset as u64,
                        frames,
                        3,
                        false,
                        &mut out,
                        2,
                        1.0,
                    );
                    if n >= 12 {
                        for pair in out.chunks_exact(2) {
                            assert!((3999..=4001).contains(&(pair[0] >> 16)));
                            assert_eq!(pair[1], 0);
                        }
                    }
                }
            }
        }
    }

    #[test]
    fn late_wet_never_replays_an_attack_or_unmutes_a_channel() {
        for frames in [256, 512] {
            let bus = PadReturns::new();
            let mut player = PadPlayout::new();
            let origin = 128u64;
            for n in 0..17 {
                let start = origin + (n * frames) as u64;
                let dry = [1000 + n as i16 * 70, 2000];
                player.capture(start, 0, &vec![dry; frames], frames);
                if n != 6 {
                    let pcm = [dry[0] + 400, 0]
                        .map(i16::to_le_bytes)
                        .concat()
                        .repeat(frames);
                    bus.publish(start, n as u32 + 1, 32768, &pcm, frames);
                }
                let mut block = vec![0; 2 * frames];
                let mut misses = 0;
                for (i, period) in block.chunks_mut(2 * 128).enumerate() {
                    for sample in period.chunks_exact_mut(2) {
                        sample.copy_from_slice(
                            &dry.map(|s| {
                                ((i32::from(s) << 16) as f32 * player.native_gain()) as i32
                            }),
                        );
                    }
                    let (_, count) = player.mix(
                        &bus,
                        start + i as u64 * 128,
                        frames,
                        3,
                        false,
                        period,
                        2,
                        1.0,
                    );
                    misses += count;
                }
                if n == 9 {
                    assert_eq!(misses, 1);
                    assert_eq!(&block[2 * 100..2 * 101], &[(1000 + 6 * 70) << 16, 0]);
                    bus.publish(
                        origin + 6 * frames as u64,
                        7,
                        0x80008000,
                        &30000i16.to_le_bytes().repeat(2 * frames),
                        frames,
                    );
                } else if n >= 8 {
                    assert_eq!(misses, 0);
                    assert_eq!(
                        &block[2 * frames - 2..],
                        &[(1000 + (n as i32 - 3) * 70 + 400) << 16, 0]
                    );
                }
            }
            player.reset();
            assert_eq!(player.native_gain(), 1.0);
        }
    }
}
