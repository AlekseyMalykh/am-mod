// Emulator-only send/return. Network workers own the sockets. Audio callbacks only
// touch preallocated queues with try_lock, and fall back to native dry when the insert has no return.
use crate::mixer_solo::{MixerSolo, Request as SoloRequest};
use crate::pad_playout::{PadPlayout, PadReturns};
use crate::returns::{
    FRAMES, Frame, MirrorRead, ReturnBus, ReturnReader, SHORT_FRAMES, StereoMirror,
};
use mpc_sample_sdk::{audio::OutputInfo, hook::HookEngine, image};
use std::{
    collections::VecDeque,
    io::{self, Read, Write},
    net::TcpStream,
    os::fd::{AsRawFd, FromRawFd, OwnedFd},
    sync::{
        Mutex, OnceLock,
        atomic::{AtomicBool, AtomicU32, AtomicU64, AtomicUsize, Ordering::*},
    },
    time::{Duration, Instant},
};
use tungstenite::{Message, protocol::WebSocketConfig};

const CACHE: usize = 8;
const MAX_OUT_SAMPLES: usize = 4096;
const RECORD_CACHE: usize = 256;
// A cold iPhone launch can take several seconds to reconnect every pad.
const RECONNECT_FRAMES: u64 = 8 * 44_100;
type Block = [Frame; FRAMES];
type Packet = (u32, u64, Block);

// Only the two native audio callbacks take this lock.
struct Capture {
    epoch: u64,
    dry: VecDeque<Frame>,
    playout: Option<PadPlayout>,
    filling: Block,
    at: usize,
    block: usize,
    block_frame: u64,
    next_frame: Option<u64>,
    pending: VecDeque<(u64, Block)>,
}
impl Capture {
    fn new() -> Self {
        Self {
            epoch: 0,
            dry: VecDeque::with_capacity(4096),
            playout: None,
            filling: [[0; 2]; FRAMES],
            at: 0,
            block: FRAMES,
            block_frame: 0,
            next_frame: None,
            pending: VecDeque::with_capacity(CACHE),
        }
    }

    fn synchronize(&mut self, epoch: u64) {
        if self.epoch != epoch {
            self.epoch = epoch;
            self.dry.clear();
            if let Some(playout) = &mut self.playout {
                playout.reset();
            }
            self.pending.clear();
            self.at = 0;
            self.next_frame = None;
        }
    }

    fn collect(&mut self, frame: u64, frames: usize, block: usize) {
        if self.block != block || self.next_frame.is_some_and(|next| next != frame) {
            self.block = block;
            self.at = 0;
        }
        self.next_frame = Some(frame + frames as u64);
        let mut offset = 0;
        while offset < frames {
            if self.at == 0 {
                self.block_frame = frame + offset as u64;
            }
            let count = (block - self.at).min(frames - offset);
            let received = count.min(self.dry.len());
            let target = &mut self.filling[self.at..self.at + count];
            if received != 0 {
                let (head, tail) = self.dry.as_slices();
                let first = received.min(head.len());
                target[..first].copy_from_slice(&head[..first]);
                target[first..received].copy_from_slice(&tail[..received - first]);
                self.dry.drain(..received);
            }
            target[received..].fill([0; 2]);
            if let Some(playout) = &mut self.playout {
                playout.capture(self.block_frame, self.at, target, block);
            }
            self.at += count;
            offset += count;
            if self.at == block {
                // A short network lock hold only delays publication of complete blocks.
                if self.pending.len() == CACHE {
                    self.pending.pop_front();
                }
                self.pending.push_back((self.block_frame, self.filling));
                self.at = 0;
            }
        }
    }

    fn publish(&mut self, packets: &Mutex<Packets>) -> bool {
        if self.pending.is_empty() {
            return false;
        }
        if let Ok(mut packets) = packets.try_lock()
            && packets.epoch == self.epoch
        {
            packets.publish(&mut self.pending);
            return true;
        }
        false
    }
}

struct Packets {
    bound: u64,
    epoch: u64,
    sent: VecDeque<Packet>,
    seq: u32,
    recording: bool,
}
impl Packets {
    fn new() -> Self {
        Self {
            bound: 0,
            epoch: 0,
            sent: VecDeque::with_capacity(CACHE),
            seq: 0,
            recording: false,
        }
    }

    fn publish(&mut self, pending: &mut VecDeque<(u64, Block)>) {
        let limit = if self.recording { RECORD_CACHE } else { CACHE };
        while let Some((frame, block)) = pending.pop_front() {
            self.seq = self.seq.wrapping_add(1);
            if self.sent.len() == limit {
                self.sent.pop_front();
            }
            self.sent.push_back((self.seq, frame, block));
        }
    }
}
struct Identity {
    instrument: AtomicUsize,
    generation: AtomicU64,
    audition_gain: AtomicU32,
}
static IDENTITIES: [Identity; crate::PAD_COUNT] = [const {
    Identity {
        instrument: AtomicUsize::new(0),
        generation: AtomicU64::new(0),
        audition_gain: AtomicU32::new(1.0f32.to_bits()),
    }
}; crate::PAD_COUNT];
static SOLO: MixerSolo = MixerSolo::new();
static SOLO_FADING: AtomicBool = AtomicBool::new(false);

pub fn update_solo(request: SoloRequest) -> Result<(), u16> {
    SOLO.update(request, activity_ms())
}

fn update_audition_gains() {
    let masks = SOLO.audible_pads(activity_ms);
    if masks.is_none() && !SOLO_FADING.load(Relaxed) {
        return;
    }
    let mut fading = false;
    for (index, id) in IDENTITIES.iter().enumerate() {
        let old = f32::from_bits(id.audition_gain.load(Relaxed));
        let audible = masks.is_none_or(|bits| bits[index / 64] & (1 << (index % 64)) != 0);
        let gain = if audible {
            (old + 0.25).min(1.0)
        } else {
            (old - 0.25).max(0.0)
        };
        if gain != old {
            id.audition_gain.store(gain.to_bits(), Relaxed);
        }
        fading |= gain != 1.0;
    }
    SOLO_FADING.store(fading, Relaxed);
}

// One preallocated return per pad. The audio callbacks never allocate a queue.
struct Pad {
    owner: AtomicBool,
    local_level: AtomicBool,
    native_monitor: AtomicBool,
    target_gain: std::sync::atomic::AtomicU32,
    insert: AtomicBool,
    dry_gain: std::sync::atomic::AtomicU32,
    capture: Mutex<Capture>,
    capture_epoch: AtomicU64,
    packets: Mutex<Packets>,
    retain_until: AtomicU64,
    reconnect_until: AtomicU64,
    bus: ReturnBus,
    timed: OnceLock<PadReturns>,
    delay_blocks: AtomicU64,
    timed_misses: AtomicU64,
    timed_late: AtomicU64,
    wake: OnceLock<Option<OwnedFd>>,
    event_driven: AtomicBool,
    timing: Timing,
    readers: [Mutex<ReturnReader>; 2],
    run: AtomicU64,
    start: AtomicU64,
    bound: AtomicU64,
    ack: std::sync::atomic::AtomicU32,
}
const TRACE_FRAMES: usize = 6 * 44100;
static USB_TRACE: OnceLock<Box<[AtomicU32]>> = OnceLock::new();
static USB_TRACE_END: AtomicU64 = AtomicU64::new(0);
static USB_XRUNS: AtomicU64 = AtomicU64::new(0);
static USB_SHORT_WRITES: AtomicU64 = AtomicU64::new(0);
static TRACE_CLIENTS: AtomicUsize = AtomicUsize::new(0);
static MIRROR: OnceLock<StereoMirror> = OnceLock::new();
static USB_CURSOR: Mutex<MirrorRead> = Mutex::new(MirrorRead::new());
static CLOCK: OnceLock<Instant> = OnceLock::new();
static CALLBACKS: [CallbackTiming; 2] = [const { CallbackTiming::new() }; 2];

struct CallbackTiming {
    last_us: AtomicU64,
    gap_over_12ms: AtomicU64,
    max_gap_us: AtomicU64,
    max_work_us: AtomicU64,
}

impl CallbackTiming {
    const fn new() -> Self {
        Self {
            last_us: AtomicU64::new(0),
            gap_over_12ms: AtomicU64::new(0),
            max_gap_us: AtomicU64::new(0),
            max_work_us: AtomicU64::new(0),
        }
    }

    fn observe(&self, now: u64) {
        let last = self.last_us.swap(now, Relaxed);
        if last != 0 {
            let gap = now.saturating_sub(last);
            self.max_gap_us.fetch_max(gap, Relaxed);
            if gap >= 12_000 {
                self.gap_over_12ms.fetch_add(1, Relaxed);
            }
        }
    }
}

static PADS: OnceLock<Box<[Pad]>> = OnceLock::new();
static OWNERS: AtomicUsize = AtomicUsize::new(0);
static RETAIN_THROUGH: AtomicU64 = AtomicU64::new(0);
static ACTIVITY: crate::pad_activity::PadActivity = crate::pad_activity::PadActivity::new();

fn capture_needed(frame: u64) -> bool {
    OWNERS.load(Acquire) != 0 || frame < RETAIN_THROUGH.load(Acquire)
}

static CAPTURE_FRAME: AtomicU64 = AtomicU64::new(0);
static ORIGINAL: AtomicUsize = AtomicUsize::new(0);
// Until the panel reports the pot position there is no safe assumed output level.
static MASTER: std::sync::atomic::AtomicU8 = std::sync::atomic::AtomicU8::new(0);
pub fn master(value: u32) {
    if value <= 127 {
        MASTER.store(value as u8, Relaxed);
    }
}
// The panel calls this before forwarding CC19 to the stock mixer. Old panels
// keep their original event and wet-return gain path.
#[unsafe(no_mangle)]
pub extern "C" fn mpcmix_monitor_volume(value: u8) -> u8 {
    if !ready() || value > 127 {
        return value;
    }
    mpc_sample_sdk::audio::set_monitor_gain(crate::returns::master_gain(value));
    127
}
static READY: AtomicBool = AtomicBool::new(false);
#[cfg(feature = "firmware-1-4")]
pub(crate) fn capture_frame() -> u64 {
    CAPTURE_FRAME.load(Relaxed)
}

pub fn ready() -> bool {
    READY.load(Acquire)
}

pub fn install() {
    if cfg!(feature = "am-mod") && ORIGINAL.load(Acquire) == 0 {
        return;
    }
    if !cfg!(feature = "sd-fx-pilot")
        && (std::env::var("MPC_CHOP_EMULATOR").as_deref() != Ok("1")
            || std::env::var("MPC_CHOP_PAD_AUDIO").as_deref() != Ok("1"))
    {
        return;
    }
    let Some(fw) = image::Firmware::find() else {
        return;
    };
    const MIX: usize = image::abi_offset(0x2769bf0, 0x2cd6490);
    if !cfg!(feature = "am-mod")
        && [0xd503233f, 0xa9bc7bfd, 0x52800000, 0x910003fd]
            .into_iter()
            .enumerate()
            .any(|(i, w)| image::read_u32(fw.base() + MIX + 4 * i) != Some(w))
    {
        return;
    }
    CLOCK.get_or_init(Instant::now);
    MIRROR.get_or_init(StereoMirror::new);
    crate::master_stream::install();
    USB_TRACE.get_or_init(|| (0..TRACE_FRAMES).map(|_| 0.into()).collect());
    mpc_sample_sdk::audio::observe_usb_writes(trace_usb_write);
    let _ = PADS.get_or_init(|| {
        (0..crate::PAD_COUNT)
            .map(|_| Pad {
                owner: false.into(),
                local_level: false.into(),
                native_monitor: false.into(),
                target_gain: 1f32.to_bits().into(),
                insert: false.into(),
                dry_gain: 1f32.to_bits().into(),
                capture: Mutex::new(Capture::new()),
                capture_epoch: 0.into(),
                packets: Mutex::new(Packets::new()),
                retain_until: 0.into(),
                reconnect_until: 0.into(),
                bus: ReturnBus::new(),
                timed: OnceLock::new(),
                delay_blocks: 0.into(),
                timed_misses: 0.into(),
                timed_late: 0.into(),
                wake: OnceLock::new(),
                event_driven: false.into(),
                timing: Timing::default(),
                readers: std::array::from_fn(|_| Mutex::new(ReturnReader::default())),
                run: 0.into(),
                start: 0.into(),
                bound: 0.into(),
                ack: 0.into(),
            })
            .collect()
    });
    #[cfg(feature = "am-mod")]
    {
        READY.store(true, Release);
    }
    #[cfg(not(feature = "am-mod"))]
    {
        let result = (|| {
            let mut hook = HookEngine::new(fw)?;
            // The firmware image and ABI are pinned before the stock application starts.
            let original = unsafe { hook.prepare(MIX, capture as *const () as usize) }?;
            hook.seal()?;
            ORIGINAL.store(original, Release);
            hook.commit()
        })();
        READY.store(result.is_ok(), Release);
        eprintln!("Chop pad audio: {result:?}");
    }
}

#[cfg(feature = "am-mod")]
pub fn set_host_mix(callback: usize) {
    ORIGINAL.store(callback, Release);
}
#[cfg(feature = "am-mod")]
pub unsafe fn host_capture(pad: usize, src: usize, dst: usize, params: usize, n: i32) -> i32 {
    unsafe { capture(pad, src, dst, params, n) }
}

pub fn identify(index: usize, instrument: usize, generation: u64) {
    if let Some(p) = IDENTITIES.get(index) {
        if p.generation.load(Acquire) != generation || p.instrument.load(Acquire) != instrument {
            p.instrument.store(0, Release);
            ACTIVITY.clear(index);
            p.generation.store(generation, Release);
            p.instrument.store(instrument, Release);
        }
    }
}

pub fn activity(bank: usize) -> [u16; 16] {
    ACTIVITY.read(bank, CAPTURE_FRAME.load(Relaxed), activity_ms())
}

fn activity_ms() -> u64 {
    CLOCK
        .get()
        .map_or(0, |clock| clock.elapsed().as_millis() as u64)
}

unsafe fn sample_planes(src: usize, params: usize) -> Option<(*const f32, *const f32, f32)> {
    unsafe {
        let gain = *((params + 16) as *const f32);
        if *((src + 0x128) as *const u8) & 1 != 0 || !gain.is_finite() || gain == 0.0 {
            return None;
        }
        let planes = *((src + 0x10) as *const *const *const f32);
        if planes.is_null() {
            return None;
        }
        let (left, right) = (*planes, *planes.add(1));
        (!left.is_null() && !right.is_null()).then_some((left, right, gain))
    }
}

type Mix = unsafe extern "C" fn(usize, usize, usize, usize, i32) -> i32;
unsafe extern "C" fn capture(pad: usize, src: usize, dst: usize, params: usize, n: i32) -> i32 {
    let mut local_params = [0u32; 5];
    let mut mix_params = params;
    let frame = CAPTURE_FRAME.load(Relaxed);
    let valid = pad != 0 && (1..=4096).contains(&n) && src != 0 && params != 0;
    if valid
        && ACTIVITY.enabled(frame)
        && let Some(index) = IDENTITIES.iter().enumerate().position(|(index, id)| {
            ACTIVITY.watches(index, frame) && id.instrument.load(Acquire) == pad
        })
        && let Some((left, right, gain)) = unsafe { sample_planes(src, params) }
    {
        let mut peak = 0.0f32;
        for i in 0..n as usize {
            peak = unsafe { peak.max((*left.add(i)).abs()).max((*right.add(i)).abs()) };
        }
        let peak = (peak * gain.abs() * f32::from(u16::MAX)) as u16;
        if peak > 0 {
            ACTIVITY.add(index, peak, activity_ms());
        }
    }
    if valid && capture_needed(frame) {
        if let Some((p, id)) = PADS.get().and_then(|pads| {
            pads.iter().zip(&IDENTITIES).find(|(p, id)| {
                let bound = p.bound.load(Acquire);
                bound != 0
                    && id.instrument.load(Acquire) == pad
                    && bound == id.generation.load(Acquire)
            })
        }) {
            if p.local_level.load(Acquire) {
                // Stock applies this gain in its own render call. No PCM or queue lock is needed.
                if id.instrument.load(Acquire) == pad
                    && id.generation.load(Acquire) == p.bound.load(Acquire)
                {
                    unsafe {
                        std::ptr::copy_nonoverlapping(
                            params as *const u32,
                            local_params.as_mut_ptr(),
                            5,
                        );
                    }
                    let gain =
                        f32::from_bits(local_params[4]) * f32::from_bits(p.dry_gain.load(Acquire));
                    local_params[4] = gain.to_bits();
                    mix_params = local_params.as_ptr() as usize;
                }
            } else if (p.owner.load(Acquire) || frame < p.retain_until.load(Relaxed))
                && let Ok(mut q) = p.capture.try_lock()
                && p.bound.load(Acquire) == id.generation.load(Acquire)
                && id.instrument.load(Acquire) == pad
            {
                q.synchronize(p.capture_epoch.load(Acquire));
                // These are the two planes and gain consumed by this exact native call.
                unsafe {
                    if let Some((l, r, gain)) = sample_planes(src, params)
                        && q.dry.len() + n as usize <= q.dry.capacity()
                    {
                        // Stock consumes the two destination indices and gain. Keep the source untouched.
                        if p.insert.load(Acquire) {
                            let dry = f32::from_bits(p.dry_gain.load(Acquire));
                            if dry < 1.0 {
                                local_params[2] = *((params + 8) as *const u32);
                                local_params[3] = *((params + 12) as *const u32);
                                local_params[4] = (gain * dry).to_bits();
                                mix_params = local_params.as_ptr() as usize;
                            }
                        }
                        for i in 0..n as usize {
                            q.dry.push_back([
                                (*l.add(i) * gain * 32767.) as i16,
                                (*r.add(i) * gain * 32767.) as i16,
                            ]);
                        }
                    }
                }
            }
        }
    }
    if valid
        && SOLO_FADING.load(Relaxed)
        && let Some(id) = IDENTITIES
            .iter()
            .find(|id| id.instrument.load(Acquire) == pad)
    {
        let audition = f32::from_bits(id.audition_gain.load(Relaxed));
        if audition != 1.0 {
            if mix_params == params {
                unsafe {
                    std::ptr::copy_nonoverlapping(
                        params as *const u32,
                        local_params.as_mut_ptr(),
                        5,
                    )
                };
            }
            local_params[4] = (f32::from_bits(local_params[4]) * audition).to_bits();
            mix_params = local_params.as_ptr() as usize;
        }
    }
    unsafe {
        std::mem::transmute::<usize, Mix>(ORIGINAL.load(Acquire))(pad, src, dst, mix_params, n)
    }
}

pub fn output(samples: &mut [i32], info: &OutputInfo) {
    let Some(pads) = PADS.get() else { return };
    if info.rate() != 44100 || !matches!(info.channels(), 2 | 4) {
        return;
    }
    // Measured on 1.3.0.12: the I2S and UAC2 playback handles are both stereo.
    // Only the analog engine clocks the send. The USB monitor mirrors the wet stream.
    let sink = match (info.channels(), info.period_out()) {
        (2 | 4, 128) => 0,
        (2, 24) if info.usb_monitor() => 1,
        _ => return,
    };
    let master = if mpc_sample_sdk::audio::monitor_active() {
        127
    } else {
        MASTER.load(Relaxed)
    };
    let frames = info.block_frames();
    let frame = if sink == 0 {
        update_audition_gains();
        CAPTURE_FRAME.fetch_add(frames as u64, Relaxed)
    } else {
        0
    };
    if !capture_needed(if sink == 0 {
        frame
    } else {
        CAPTURE_FRAME.load(Relaxed)
    }) {
        if sink == 0
            && let Some(bus) = MIRROR.get()
        {
            bus.invalidate();
        }
        apply_master(sink, samples, info, frame);
        return;
    }
    let trace = if TRACE_CLIENTS.load(Relaxed) != 0 {
        CLOCK.get()
    } else {
        None
    };
    let began = trace.map(|clock| {
        let at = clock.elapsed().as_micros() as u64;
        CALLBACKS[sink].observe(at);
        at
    });
    if sink == 1 {
        if let Some(mirror) = MIRROR.get()
            && let Ok(mut cursor) = USB_CURSOR.try_lock()
        {
            cursor.add(mirror, samples, info.usb_previous_write());
        }
        apply_master(sink, samples, info, frame);
        observe_work(trace, began, sink);
        return;
    }
    let mut return_mix = [0; MAX_OUT_SAMPLES];
    let master = crate::returns::master_gain(master);
    let mirrored = samples.len() <= return_mix.len() && MIRROR.get().is_some();
    let mix = if mirrored {
        &mut return_mix[..samples.len()]
    } else {
        &mut *samples
    };
    for (p, id) in pads.iter().zip(&IDENTITIES) {
        let output_gain = master * f32::from_bits(id.audition_gain.load(Relaxed));
        let bound = p.bound.load(Acquire);
        if bound == 0 || bound != id.generation.load(Acquire) {
            continue;
        }
        if p.local_level.load(Acquire) {
            if sink == 0 {
                let target = if !p.owner.load(Acquire) && frame >= p.reconnect_until.load(Acquire) {
                    1.0
                } else {
                    f32::from_bits(p.target_gain.load(Acquire))
                };
                let old = f32::from_bits(p.dry_gain.load(Acquire));
                let next = if (target - old).abs() < 0.00001 {
                    target
                } else {
                    (target + old) * 0.5
                };
                p.dry_gain.store(next.to_bits(), Release);
            }
            continue;
        }
        let delay_blocks = p.delay_blocks.load(Acquire);
        if delay_blocks == 0
            && p.owner.load(Acquire)
            && let Ok(mut reader) = p.readers[sink].try_lock()
            && !(p.native_monitor.load(Acquire) && reader.idle())
        {
            let ack = reader.mix(
                &p.bus,
                p.run.load(Acquire),
                p.start.load(Acquire),
                mix,
                info.channels(),
                output_gain,
                sink,
            );
            if sink == 0 {
                p.dry_gain.store(reader.dry_gain().to_bits(), Release);
            }
            if sink == 0 && ack != 0 {
                p.ack.store(ack, Relaxed);
            }
        }
        if sink != 0 {
            continue;
        }
        if !p.owner.load(Acquire) && frame >= p.retain_until.load(Relaxed) {
            continue;
        }
        if let Ok(mut q) = p.capture.try_lock() {
            q.synchronize(p.capture_epoch.load(Acquire));
            let block = p.bus.block_frames();
            q.collect(frame, frames, block);
            if delay_blocks != 0
                && let (Some(playout), Some(bus)) = (&mut q.playout, p.timed.get())
            {
                let (ack, misses) = playout.mix(
                    bus,
                    frame,
                    block,
                    delay_blocks,
                    p.native_monitor.load(Acquire)
                        || (!p.owner.load(Acquire) && frame >= p.reconnect_until.load(Acquire)),
                    mix,
                    info.channels(),
                    output_gain,
                );
                p.dry_gain.store(playout.native_gain().to_bits(), Release);
                if ack != 0 {
                    p.ack.store(ack, Relaxed);
                }
                if misses != 0 {
                    p.timed_misses.fetch_add(u64::from(misses), Relaxed);
                }
            }
            if q.publish(&p.packets)
                && p.event_driven.load(Relaxed)
                && let Some(Some(wake)) = p.wake.get()
            {
                let one = 1u64;
                // Nonblocking eventfd. A full counter already has a pending wake.
                unsafe { libc::write(wake.as_raw_fd(), (&one as *const u64).cast(), 8) };
            }
        }
    }
    if mirrored && let Some(bus) = MIRROR.get() {
        bus.publish(mix, info.channels());
        for (dry, wet) in samples.iter_mut().zip(return_mix) {
            *dry = dry.saturating_add(wet);
        }
    }
    apply_master(sink, samples, info, frame);
    observe_work(trace, began, sink);
}

// Accumulate both physical output channels between panel refreshes. Bitwise OR
// retains each channel's highest five-segment bar, including a one-block kick.
static PANEL_LEVELS: AtomicU32 = AtomicU32::new(0);
static PANEL_LAST: AtomicU32 = AtomicU32::new(0);

#[unsafe(no_mangle)]
pub extern "C" fn mpcmix_take_output_bars() -> i32 {
    let levels = PANEL_LEVELS.swap(0, Relaxed);
    PANEL_LAST.store(levels, Relaxed);
    if levels & 0x10000 == 0 {
        -1
    } else {
        (levels & 0xffff) as i32
    }
}

fn panel_bar(peak: u32) -> u32 {
    // -40, -24, -12, -6, -1 dBFS. The two stock LED CCs use thermometer codes.
    let count = [
        21_474_836,
        135_497_058,
        539_423_504,
        1_076_291_389,
        1_913_946_816,
    ]
    .partition_point(|threshold| peak >= *threshold);
    (1 << count) - 1
}

fn apply_master(sink: usize, samples: &mut [i32], info: &OutputInfo, frame: u64) {
    crate::master_stream::output(
        sink,
        samples,
        info.channels(),
        frame,
        info.usb_previous_write(),
    );
    crate::master::process(sink, samples, info.channels());
    if sink == 0 && (OWNERS.load(Relaxed) != 0 || crate::master_stream::mirroring()) {
        let mut peaks = [0; 2];
        for pair in samples.chunks_exact(info.channels()) {
            for ch in 0..2 {
                peaks[ch] = peaks[ch].max(pair[ch].unsigned_abs());
            }
        }
        let gain = f64::from(mpc_sample_sdk::audio::monitor_gain());
        let bars = peaks.map(|peak| panel_bar((f64::from(peak) * gain) as u32));
        PANEL_LEVELS.fetch_or(0x10000 | bars[0] | bars[1] << 8, Relaxed);
    }
}

fn observe_work(trace: Option<&Instant>, began: Option<u64>, sink: usize) {
    if let (Some(clock), Some(began)) = (trace, began) {
        let us = (clock.elapsed().as_micros() as u64).saturating_sub(began);
        CALLBACKS[sink].max_work_us.fetch_max(us, Relaxed);
    }
}

pub fn connect(
    stream: TcpStream,
    route: &str,
    store: crate::model::Shared,
    stamp_frames: bool,
    flush: bool,
    native_monitor_requested: bool,
    compact_pcm_requested: bool,
    after_frame: Option<u64>,
    trace: bool,
    conservative_buffer: bool,
    delta_pcm_requested: bool,
    short_requested: bool,
    timed_requested: bool,
) -> io::Result<()> {
    let bad = || io::Error::other("Pad send unavailable or stale");
    let parts: Vec<_> = route.split('/').collect();
    if !READY.load(Acquire) || parts.len() != 6 {
        return Err(bad());
    }
    let index = parts[4].parse::<usize>().map_err(|_| bad())?;
    let recording = parts[2] == "pad-record";
    let native_monitor = recording && native_monitor_requested;
    let stamp_frames = stamp_frames || recording;
    let short =
        short_requested && parts[2] == "pad-insert" && stamp_frames && compact_pcm_requested;
    let block_frames = if short { SHORT_FRAMES } else { FRAMES };
    let pcm_bytes = 4 * block_frames;
    let timed = timed_requested && stamp_frames && (recording || parts[2] == "pad-insert");
    let delta_pcm =
        !short && delta_pcm_requested && compact_pcm_requested && !recording && stamp_frames;
    let generation = parts[5]
        .strip_prefix("sample-")
        .and_then(|s| s.parse::<u64>().ok())
        .filter(|g| *g != 0)
        .ok_or_else(bad)?;
    let state = store.lock().map_err(|_| bad())?.read();
    let id = IDENTITIES.get(index).ok_or_else(bad)?;
    let p = PADS
        .get()
        .and_then(|pads| pads.get(index))
        .ok_or_else(bad)?;
    if state.session_id != parts[3]
        || id.generation.load(Acquire) != generation
        || id.instrument.load(Acquire) == 0
    {
        return Err(bad());
    }
    stream.set_nodelay(true)?;
    let config = WebSocketConfig::default()
        .read_buffer_size(4096)
        .write_buffer_size(if native_monitor { 16 * 1024 } else { 0 })
        .max_message_size(Some(8 + 4 * FRAMES))
        .max_frame_size(Some(8 + 4 * FRAMES));
    let mut ws = tungstenite::accept_with_config(
        AudioSocket {
            stream,
            event_driven: false,
        },
        Some(config),
    )
    .map_err(io::Error::other)?;
    ws.get_mut()
        .stream
        .set_read_timeout(Some(Duration::from_millis(2)))?;
    ws.get_mut()
        .stream
        .set_write_timeout(Some(Duration::from_millis(150)))?;
    if p.owner
        .compare_exchange(false, true, AcqRel, Relaxed)
        .is_err()
    {
        return Err(io::Error::other("Pad already connected"));
    }
    struct OwnerGuard<'a>(&'a Pad, bool);
    impl Drop for OwnerGuard<'_> {
        fn drop(&mut self) {
            let p = self.0;
            if self.1 {
                TRACE_CLIENTS.fetch_sub(1, Relaxed);
            }
            p.event_driven.store(false, Relaxed);
            if let Ok(mut q) = p.packets.lock() {
                if !q.recording
                    && q.bound != 0
                    && (p.delay_blocks.load(Acquire) != 0 || p.local_level.load(Acquire))
                {
                    // Keep the sample clock and the last returned strip gains while the
                    // phone is restarting. Finish with the normal wet/native crossfade.
                    let deadline = CAPTURE_FRAME.load(Acquire) + RECONNECT_FRAMES;
                    let until = deadline + crate::returns::ROUTE_FADE as u64 + 2048;
                    p.reconnect_until.store(deadline, Release);
                    p.retain_until.store(until, Release);
                    RETAIN_THROUGH.fetch_max(until, AcqRel);
                } else if q.recording {
                    p.delay_blocks.store(0, Release);
                    p.insert.store(false, Release);
                    let until = CAPTURE_FRAME.load(Relaxed) + (RECORD_CACHE * FRAMES) as u64;
                    p.retain_until.store(until, Relaxed);
                    RETAIN_THROUGH.fetch_max(until, Release);
                } else {
                    p.delay_blocks.store(0, Release);
                    p.insert.store(false, Release);
                    p.bound.store(0, Release);
                    q.sent.clear();
                    q.bound = 0;
                }
            }
            p.owner.store(false, Release);
            OWNERS.fetch_sub(1, AcqRel);
        }
    }
    OWNERS.fetch_add(1, AcqRel);
    if trace {
        TRACE_CLIENTS.fetch_add(1, Relaxed);
    }
    let _release = OwnerGuard(p, trace);
    if id.generation.load(Acquire) != generation {
        return Err(bad());
    }
    let delay_blocks = if timed {
        // Leave two 256-frame periods for transport after capture at either quantum.
        1 + (512 / block_frames) as u64 + u64::from(conservative_buffer)
    } else {
        0
    };
    let reconnect = timed
        && !recording
        && p.bound.load(Acquire) == generation
        && p.reconnect_until.load(Acquire) > CAPTURE_FRAME.load(Acquire)
        && p.bus.block_frames() == block_frames
        && p.delay_blocks.load(Acquire) == delay_blocks;
    let resume_level = parts[2] == "pad-level"
        && p.local_level.load(Acquire)
        && p.bound.load(Acquire) == generation
        && p.reconnect_until.load(Acquire) > CAPTURE_FRAME.load(Acquire);
    {
        let mut capture = p.capture.lock().map_err(|_| bad())?;
        if timed {
            p.timed.get_or_init(PadReturns::new);
            if !reconnect {
                capture.playout.get_or_insert_with(PadPlayout::new).reset();
            }
        } else {
            capture.playout = None;
        }
    }
    p.timed_misses.store(0, Relaxed);
    p.timed_late.store(0, Relaxed);
    let (mut cursor, mut replay_through) = {
        let mut q = p.packets.lock().map_err(|_| bad())?;
        let resume = recording
            && q.recording
            && q.bound == generation
            && after_frame.is_some()
            && CAPTURE_FRAME.load(Relaxed) < p.retain_until.load(Relaxed);
        if !resume {
            q.sent.clear();
            q.seq = 0;
            if !reconnect {
                q.epoch = p.capture_epoch.fetch_add(1, AcqRel).wrapping_add(1);
            }
        }
        q.recording = recording;
        if recording && q.sent.capacity() < RECORD_CACHE {
            let len = q.sent.len();
            q.sent.reserve_exact(RECORD_CACHE - len);
        }
        if !recording && q.sent.capacity() > CACHE {
            q.sent.shrink_to(CACHE);
        }
        let cursor = if let Some(after) = after_frame.filter(|_| resume) {
            q.sent
                .get(q.sent.partition_point(|(_, frame, _)| *frame <= after))
                .map_or(q.seq + 1, |(seq, _, _)| *seq)
        } else {
            q.seq + 1
        };
        q.bound = generation;
        p.start.store(p.bus.end.load(Acquire), Release);
        p.bus.set_short_blocks(short);
        p.run.fetch_add(1, AcqRel);
        p.ack.store(0, Relaxed);
        p.native_monitor.store(false, Release);
        if !reconnect && !resume_level {
            p.dry_gain.store(1f32.to_bits(), Release);
        }
        if !resume_level {
            p.target_gain.store(1f32.to_bits(), Release);
        }
        p.reconnect_until.store(0, Release);
        p.retain_until.store(0, Release);
        p.local_level.store(parts[2] == "pad-level", Release);
        p.insert
            .store(recording || parts[2] == "pad-insert", Release);
        p.delay_blocks.store(delay_blocks, Release);
        p.bound.store(generation, Release);
        (cursor, if resume { q.seq } else { 0 })
    };
    if parts[2] == "pad-level" {
        ws.get_mut()
            .stream
            .set_read_timeout(Some(Duration::from_secs(5)))?;
        while id.generation.load(Acquire) == generation {
            match ws.read() {
                // Half-decibel attenuation steps. 120 is the silent bottom detent.
                Ok(Message::Binary(bytes)) if bytes.len() == 1 && bytes[0] <= 120 => {
                    let gain = if bytes[0] == 120 {
                        0.0
                    } else {
                        10f32.powf(-f32::from(bytes[0]) / 40.)
                    };
                    p.target_gain.store(gain.to_bits(), Release);
                    ws.send(Message::Binary(bytes)).map_err(io::Error::other)?;
                }
                Ok(Message::Ping(_) | Message::Pong(_)) => {}
                _ => break,
            }
        }
        return Ok(());
    }
    let wake = if compact_pcm_requested && !recording {
        p.wake
            .get_or_init(|| {
                let fd = unsafe { libc::eventfd(0, libc::EFD_CLOEXEC | libc::EFD_NONBLOCK) };
                (fd >= 0).then(|| unsafe { OwnedFd::from_raw_fd(fd) })
            })
            .as_ref()
    } else {
        None
    };
    ws.get_mut().event_driven = wake.is_some();
    p.event_driven.store(wake.is_some(), Relaxed);
    p.timing.reset();
    p.bus.trace(trace);

    p.bus.low_delay(wake.is_some() && !conservative_buffer);
    let mut sent_at = [(0, None); CACHE];
    let mut source_frames = [(0, 0); CACHE];
    let mut pcm = [0; 4 * FRAMES];
    let mut last = 0;
    let mut last_return = 0;
    let mut heard = Instant::now();
    let timeout = if recording {
        Duration::from_millis(750)
    } else {
        Duration::from_secs(3)
    };
    let mut batched = false;
    while id.generation.load(Acquire) == generation && heard.elapsed() < timeout {
        let direct = native_monitor && p.native_monitor.load(Acquire);
        if direct != batched {
            // A clean stem is monitored on the MPC, so its network worker can wake less often.
            ws.get_mut()
                .stream
                .set_read_timeout(Some(Duration::from_millis(if direct { 18 } else { 2 })))?;
            batched = direct;
        }
        let mut wrote = false;
        for _ in 0..if direct || wake.is_some() { 4 } else { 1 } {
            let packet = {
                let mut q = p.packets.lock().map_err(|_| bad())?;
                let block = if recording {
                    q.sent.front().and_then(|(first, _, _)| {
                        cursor = cursor.max(*first);
                        q.sent.get((cursor - first) as usize).copied()
                    })
                } else {
                    q.sent.pop_front()
                };
                block.map(|(seq, frame, b)| {
                    cursor = seq + 1;
                    (
                        seq,
                        p.ack.load(Relaxed),
                        frame,
                        b,
                        recording && (seq <= replay_through || q.seq - seq >= CACHE as u32),
                    )
                })
            };
            if let Some((seq, played, frame, block, replay)) = packet {
                if timed {
                    source_frames[seq as usize % CACHE] = (seq, frame);
                }
                if trace {
                    let age = CAPTURE_FRAME
                        .load(Relaxed)
                        .saturating_sub(frame + block_frames as u64);
                    p.timing.ready_age_frames.fetch_max(age, Relaxed);
                    sent_at[seq as usize % CACHE] = (seq, Some(Instant::now()));
                }
                let mut wire =
                    Vec::with_capacity(8 + 4 * FRAMES + if stamp_frames { 8 } else { 0 });
                let block = &block[..block_frames];
                let compact = compact_pcm_requested && !recording;
                let flags = (if native_monitor { 1 << 29 } else { 0 })
                    | (if compact { 1 << 28 } else { 0 })
                    | (if flush { 1 << 31 } else { 0 })
                    | (if replay { 1 << 30 } else { 0 })
                    | (if short { 1 << 26 } else { 0 });
                let mask = if short {
                    0x03ff_ffff
                } else if delta_pcm {
                    0x07ff_ffff
                } else if compact {
                    0x0fff_ffff
                } else if native_monitor {
                    0x1fff_ffff
                } else {
                    0x3fff_ffff
                };
                let base_header = (played & mask) | flags;
                wire.extend(seq.to_le_bytes());
                wire.extend(base_header.to_le_bytes());
                if !(compact_pcm_requested && block.iter().all(|frame| *frame == [0, 0])) {
                    if delta_pcm {
                        crate::pcm_delta::encode(block.iter().flatten().copied(), &mut wire);
                    }
                    if delta_pcm && wire.len() <= 1416 {
                        wire[4..8].copy_from_slice(&(base_header | 1 << 27).to_le_bytes());
                    } else {
                        wire.resize(8 + pcm_bytes, 0);
                        for (dst, &[l, r]) in wire[8..].chunks_exact_mut(4).zip(block) {
                            dst[..2].copy_from_slice(&l.to_le_bytes());
                            dst[2..].copy_from_slice(&r.to_le_bytes());
                        }
                    }
                }
                if stamp_frames {
                    wire.extend(frame.to_le_bytes());
                }
                ws.write(Message::Binary(wire.into()))
                    .map_err(io::Error::other)?;
                wrote = true;
                if replay {
                    heard = Instant::now();
                }
            } else {
                break;
            }
        }
        if wrote {
            ws.flush().map_err(io::Error::other)?;
        }
        match ws.read() {
            Ok(Message::Binary(bytes)) if flush && bytes.as_ref() == [0x53] => {
                {
                    let mut q = p.packets.lock().map_err(|_| bad())?;
                    if !recording {
                        q.sent.clear();
                    }
                    q.epoch = p.capture_epoch.fetch_add(1, AcqRel).wrapping_add(1);
                    last = q.seq;
                    if recording {
                        replay_through = q.seq;
                    }
                    p.start.store(p.bus.end.load(Acquire), Release);
                    p.run.fetch_add(1, AcqRel);
                    p.ack.store(0, Relaxed);
                }
                last_return = 0;
                heard = Instant::now();
                ws.send(Message::Binary(bytes)).map_err(io::Error::other)?;
            }
            Ok(Message::Binary(bytes)) if native_monitor && bytes.len() == 4 => {
                let seq = u32::from_le_bytes(bytes[..4].try_into().map_err(|_| bad())?);
                let issued = p.packets.lock().map_err(|_| bad())?.seq;
                if seq > last && seq <= issued {
                    last = seq;
                    heard = Instant::now();
                    // Drain any previous processed audio using the existing wet/dry fade.
                    p.native_monitor.store(true, Release);
                }
            }
            Ok(Message::Binary(bytes))
                if bytes.len() == 8 + pcm_bytes
                    || (compact_pcm_requested && !recording && bytes.len() == 8)
                    || (delta_pcm && (8 + 2 * FRAMES..=1416).contains(&bytes.len())) =>
            {
                let seq = u32::from_le_bytes(bytes[..4].try_into().map_err(|_| bad())?);
                let issued = p.packets.lock().map_err(|_| bad())?.seq;
                if seq > last && seq <= issued && issued - seq < CACHE as u32 {
                    heard = Instant::now();
                    last = seq;
                    if p.native_monitor.swap(false, AcqRel) {
                        p.start.store(p.bus.end.load(Acquire), Release);
                        p.run.fetch_add(1, AcqRel);
                    }
                    if trace {
                        let stamp = &mut sent_at[seq as usize % CACHE];
                        if stamp.0 == seq
                            && let Some(started) = stamp.1.take()
                        {
                            let ms = started.elapsed().as_millis() as usize;
                            p.timing.rtt[ms.min(64)].fetch_add(1, Relaxed);
                        }
                        if last_return != 0 && seq != last_return + 1 {
                            p.timing
                                .missing
                                .fetch_add(u64::from(seq - last_return - 1), Relaxed);
                        }
                        last_return = seq;
                    }
                    let decoded = if delta_pcm && bytes.len() != 8 && bytes.len() != 8 + 4 * FRAMES
                    {
                        if !crate::pcm_delta::decode(&bytes[8..], &mut pcm) {
                            return Err(io::Error::other("Invalid delta PCM block"));
                        }
                        &pcm[..]
                    } else {
                        &bytes[8..]
                    };
                    if timed {
                        let (sent, start) = source_frames[seq as usize % CACHE];
                        if sent == seq
                            && CAPTURE_FRAME.load(Acquire)
                                <= start + delay_blocks * block_frames as u64
                        {
                            let gain =
                                u32::from_le_bytes(bytes[4..8].try_into().map_err(|_| bad())?);
                            p.timed.get().ok_or_else(bad)?.publish(
                                start,
                                seq,
                                gain,
                                decoded,
                                block_frames,
                            );
                        } else {
                            p.timed_late.fetch_add(1, Relaxed);
                        }
                    } else {
                        p.bus.append(seq, decoded);
                    }
                }
            }
            Err(tungstenite::Error::Io(e))
                if matches!(
                    e.kind(),
                    io::ErrorKind::WouldBlock | io::ErrorKind::TimedOut
                ) =>
            {
                if !wrote && let Some(wake) = wake {
                    ws.get_ref().wait(wake)?;
                }
            }
            Ok(Message::Ping(_) | Message::Pong(_)) => {}
            _ => break,
        }
    }
    Ok(())
}

pub(crate) struct AudioSocket {
    pub(crate) stream: TcpStream,
    pub(crate) event_driven: bool,
}

impl AudioSocket {
    pub(crate) fn wait(&self, wake: &OwnedFd) -> io::Result<()> {
        let mut fds = [
            libc::pollfd {
                fd: self.stream.as_raw_fd(),
                events: libc::POLLIN,
                revents: 0,
            },
            libc::pollfd {
                fd: wake.as_raw_fd(),
                events: libc::POLLIN,
                revents: 0,
            },
        ];
        let result = unsafe { libc::poll(fds.as_mut_ptr(), fds.len() as libc::nfds_t, 100) };
        if result < 0 {
            let err = io::Error::last_os_error();
            if err.kind() != io::ErrorKind::Interrupted {
                return Err(err);
            }
        }
        if fds[1].revents & libc::POLLIN != 0 {
            let mut count = 0u64;
            // Another block can arrive after this read; it leaves a fresh wake pending.
            unsafe { libc::read(wake.as_raw_fd(), (&mut count as *mut u64).cast(), 8) };
        }
        Ok(())
    }
}

impl Read for AudioSocket {
    fn read(&mut self, buf: &mut [u8]) -> io::Result<usize> {
        if !self.event_driven {
            return self.stream.read(buf);
        }
        // Keep writes bounded and blocking. Only reads must yield back to the event loop.
        let n = unsafe {
            libc::recv(
                self.stream.as_raw_fd(),
                buf.as_mut_ptr().cast(),
                buf.len(),
                libc::MSG_DONTWAIT,
            )
        };
        if n < 0 {
            Err(io::Error::last_os_error())
        } else {
            Ok(n as usize)
        }
    }
}

impl Write for AudioSocket {
    fn write(&mut self, buf: &[u8]) -> io::Result<usize> {
        self.stream.write(buf)
    }
    fn flush(&mut self) -> io::Result<()> {
        self.stream.flush()
    }
}

struct Timing {
    ready_age_frames: AtomicU64,
    missing: AtomicU64,
    rtt: [AtomicU64; 65],
}

impl Default for Timing {
    fn default() -> Self {
        Self {
            ready_age_frames: 0.into(),
            missing: 0.into(),
            rtt: std::array::from_fn(|_| 0.into()),
        }
    }
}

impl Timing {
    fn reset(&self) {
        self.ready_age_frames.store(0, Relaxed);
        self.missing.store(0, Relaxed);
        for bin in &self.rtt {
            bin.store(0, Relaxed);
        }
    }
}

fn trace_usb_write(samples: &[i32], written: i64) {
    if TRACE_CLIENTS.load(Relaxed) == 0 {
        return;
    }
    if written == -i64::from(libc::EPIPE) {
        USB_XRUNS.fetch_add(1, Relaxed);
    }
    let frames = (written.max(0) as usize).min(samples.len() / 2);
    if frames < samples.len() / 2 {
        USB_SHORT_WRITES.fetch_add(1, Relaxed);
    }
    if let Some(ring) = USB_TRACE.get() {
        let start = USB_TRACE_END.load(Relaxed);
        for (i, frame) in samples.chunks_exact(2).take(frames).enumerate() {
            let word = ((frame[0] >> 16) as u16 as u32) | ((frame[1] as u32) & 0xffff_0000);
            ring[(start as usize + i) % TRACE_FRAMES].store(word, Relaxed);
        }
        USB_TRACE_END.store(start + frames as u64, Release);
    }
}

pub fn trace_wav() -> Option<Vec<u8>> {
    if TRACE_CLIENTS.load(Relaxed) == 0 {
        return None;
    }
    let ring = USB_TRACE.get()?;
    let end = USB_TRACE_END.load(Acquire);
    if end == 0 {
        return None;
    }
    // Leave room between the snapshot and the realtime writer during the read.
    let start = end.saturating_sub((TRACE_FRAMES - 4410) as u64);
    let bytes = (end - start) as u32 * 4;
    let mut wav = Vec::with_capacity(bytes as usize + 44);
    wav.extend(b"RIFF");
    wav.extend((36 + bytes).to_le_bytes());
    wav.extend(b"WAVEfmt ");
    wav.extend(16u32.to_le_bytes());
    wav.extend(1u16.to_le_bytes());
    wav.extend(2u16.to_le_bytes());
    wav.extend(44100u32.to_le_bytes());
    wav.extend(176400u32.to_le_bytes());
    wav.extend(4u16.to_le_bytes());
    wav.extend(16u16.to_le_bytes());
    wav.extend(b"data");
    wav.extend(bytes.to_le_bytes());
    for i in start..end {
        wav.extend(ring[i as usize % TRACE_FRAMES].load(Relaxed).to_le_bytes());
    }
    Some(wav)
}

pub fn timing() -> serde_json::Value {
    let Some(pads) = PADS.get() else {
        return serde_json::json!([]);
    };
    let pads = serde_json::Value::Array(
        pads.iter()
            .enumerate()
            .filter(|(_, p)| p.owner.load(Acquire) && (p.bus.tracing() || p.delay_blocks.load(Acquire) != 0))
            .map(|(index, p)| {
                serde_json::json!({
                    "pad": index, "eventDriven": p.event_driven.load(Relaxed),
                    "maxReadyAgeFrames": p.timing.ready_age_frames.load(Relaxed),
                    "roundTripMs": p.timing.rtt.iter().map(|b| b.load(Relaxed)).collect::<Vec<_>>(),
                    "missingReturns": p.timing.missing.load(Relaxed),
                    "stereoUnderruns": p.bus.underruns(),
                    "playoutBufferFrames": p.delay_blocks.load(Acquire) * p.bus.block_frames() as u64,
                    "playoutMisses": p.timed_misses.load(Relaxed),
                    "lateReturns": p.timed_late.load(Relaxed),
                })
            })
            .collect(),
    );
    let callbacks = CALLBACKS
        .iter()
        .map(|t| {
            serde_json::json!({
                "maxGapUs": t.max_gap_us.load(Relaxed),
                "gapsAtLeast12Ms": t.gap_over_12ms.load(Relaxed),
                "maxWorkUs": t.max_work_us.load(Relaxed),
            })
        })
        .collect::<Vec<_>>();
    let master_insert = crate::master_stream::stats();
    serde_json::json!({"pads": pads, "masterInsert": master_insert, "panelOutputBars": PANEL_LAST.load(Relaxed), "callbacksAnalogUsb": callbacks, "usbMonitorUnderruns": MIRROR.get().map(StereoMirror::underruns), "alsaUsbXruns": USB_XRUNS.load(Relaxed), "alsaUsbShortWrites": USB_SHORT_WRITES.load(Relaxed), "alsaUsbAcceptedFrames": USB_TRACE_END.load(Relaxed)})
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn capture_wraps_the_source_ring_and_pads_only_missing_frames() {
        let mut audio = Capture::new();
        let cap = audio.dry.capacity();
        audio.dry.extend((0..cap - 5).map(|_| [0; 2]));
        audio.dry.drain(..cap - 6);
        audio.dry.extend((1..=99).map(|n| [n, -n]));
        assert!(!audio.dry.as_slices().1.is_empty());
        audio.collect(1000, 65, FRAMES);
        audio.collect(1065, FRAMES + 17 - 65, FRAMES);
        let (at, block) = audio.pending.pop_front().unwrap();
        assert_eq!(at, 1000);
        for (i, pair) in block.iter().enumerate() {
            let v = if i < 100 { i as i16 } else { 0 };
            assert_eq!(*pair, [v, -v]);
        }
        assert_eq!(audio.at, 17);
        assert_eq!(audio.block_frame, 1000 + FRAMES as u64);
        assert_eq!(&audio.filling[..17], &[[0; 2]; 17]);
    }

    #[test]
    fn network_lock_does_not_drop_audio_frames() {
        let packets = Mutex::new(Packets::new());
        let mut audio = Capture::new();
        let held = packets.lock().unwrap();
        for start in (0..FRAMES * 3).step_by(128) {
            audio
                .dry
                .extend((start..start + 128).map(|i| [i as i16, -(i as i16)]));
            audio.collect(start as u64, 128, FRAMES);
            audio.publish(&packets);
        }
        assert_eq!(audio.pending.len(), 3);
        drop(held);

        audio.publish(&packets);
        let packets = packets.lock().unwrap();
        assert_eq!(packets.sent.len(), 3);
        for (index, (seq, frame, samples)) in packets.sent.iter().enumerate() {
            assert_eq!((*seq, *frame), (index as u32 + 1, (index * FRAMES) as u64));
            for (relative, sample) in samples.iter().enumerate() {
                let value = (index * FRAMES + relative) as i16;
                assert_eq!(*sample, [value, -value]);
            }
        }
    }
}
