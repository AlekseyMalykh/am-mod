use crate::returns::{ROUTE_FADE, ROUTE_ONE, route_gain};
const FRAMES: usize = 512;
const SHORT: usize = 256;
const FAST: usize = 128;
const SLOTS: usize = 8;
const COMPACT: u32 = 1 << 28;
const SHORT_PCM: u32 = 1 << 26;
const FAST_PCM: u32 = 1 << 25;
const FADE: i64 = 128;
const PACKET: usize = 8 + 4 * FRAMES;

type Stereo = [i16; 2];

type Block = [Stereo; FRAMES];

#[derive(Clone, Copy)]
struct Input {
    start: u64,
    filled: usize,
    pcm: Block,
}

impl Input {
    const EMPTY: Self = Self {
        start: u64::MAX,
        filled: 0,
        pcm: [[0; 2]; FRAMES],
    };
}

struct Slot {
    dry: Input,
    sent: bool,
    returned: bool,
    wet: Block,
}

impl Slot {
    const EMPTY: Self = Self {
        dry: Input::EMPTY,
        sent: false,
        returned: false,
        wet: [[0; 2]; FRAMES],
    };
}

struct Stream {
    slots: [Slot; SLOTS],
    ack: u32,
    frames: usize,
}

impl Stream {
    const EMPTY: Self = Self {
        slots: [const { Slot::EMPTY }; SLOTS],
        ack: 0,
        frames: FRAMES,
    };

    fn publish(&mut self, input: Input) {
        let slot = &mut self.slots[block_index(input.start, self.frames)];
        slot.dry = input;
        slot.sent = false;
        slot.returned = false;
    }

    #[cfg(test)]
    fn take_return(&mut self, start: u64) -> Option<Block> {
        let slot = &self.slots[block_index(start, self.frames)];
        if slot.dry.start == start && slot.returned {
            self.ack = sequence(start, self.frames);
            Some(slot.wet)
        } else {
            None
        }
    }

    fn send(&mut self, frame: u64, packet: &mut [u8; PACKET]) -> Option<(usize, u64)> {
        let delay = delay(self.frames);
        let Some(slot) = self
            .slots
            .iter_mut()
            .filter(|slot| {
                slot.dry.filled == self.frames && !slot.sent && frame < slot.dry.start + delay
            })
            .min_by_key(|slot| slot.dry.start)
        else {
            return None;
        };
        slot.sent = true;
        packet[..4].copy_from_slice(&sequence(slot.dry.start, self.frames).to_le_bytes());
        let header = match self.frames {
            FAST => (self.ack & 0x01ff_ffff) | COMPACT | SHORT_PCM | FAST_PCM,
            SHORT => (self.ack & 0x03ff_ffff) | COMPACT | SHORT_PCM,
            _ => self.ack,
        };
        packet[4..8].copy_from_slice(&header.to_le_bytes());
        let dry = &slot.dry.pcm[..self.frames];
        if self.frames < FRAMES && dry.iter().all(|pair| *pair == [0, 0]) {
            return Some((8, slot.dry.start));
        }
        let length = 8 + 4 * self.frames;
        for (out, sample) in packet[8..length]
            .chunks_exact_mut(2)
            .zip(dry.iter().flatten())
        {
            out.copy_from_slice(&sample.to_le_bytes());
        }
        Some((length, slot.dry.start))
    }

    fn receive(&mut self, frame: u64, packet: &[u8]) -> Option<u64> {
        if !self.valid_length(packet.len()) {
            return None;
        }
        let delay = delay(self.frames);
        let seq = u32::from_le_bytes([packet[0], packet[1], packet[2], packet[3]]);
        let Some(slot) = self.slots.iter_mut().find(|slot| {
            slot.sent
                && !slot.returned
                && sequence(slot.dry.start, self.frames) == seq
                && frame <= slot.dry.start + delay
        }) else {
            return None;
        };
        let wet = &mut slot.wet[..self.frames];
        if packet.len() == 8 {
            wet.fill([0, 0]);
        } else {
            for (input, sample) in packet[8..].chunks_exact(2).zip(wet.iter_mut().flatten()) {
                *sample = i16::from_le_bytes([input[0], input[1]]);
            }
        }
        slot.returned = true;
        Some(slot.dry.start)
    }

    fn valid_length(&self, length: usize) -> bool {
        length == 8 + 4 * self.frames || (self.frames < FRAMES && length == 8)
    }
}

fn sequence(start: u64, frames: usize) -> u32 {
    // Keep the high position bits reserved for the existing PadHost protocol.
    1 + ((start / frames as u64) % 0x7fff_fffe) as u32
}

fn delay(frames: usize) -> u64 {
    // Keep an extra native output period for the 128-frame USB round trip.
    (if frames == FAST { 4 } else { 3 } * frames) as u64
}

fn block_index(start: u64, frames: usize) -> usize {
    (start / frames as u64) as usize % SLOTS
}

// The audio thread owns the dry history. Waiting for the network worker, or
// losing one return, cannot move the playhead to a different source frame.
struct Monitor {
    input: [Input; SLOTS],
    generation: u64,
    frames: usize,
    path: i64,
    effect: i64,
    healthy: usize,
    missing: usize,
    wet: Option<Block>,
    delta: [i64; 2],
    last: [i32; 2],
}

impl Monitor {
    const DRY: Self = Self {
        input: [Input::EMPTY; SLOTS],
        generation: 0,
        frames: FRAMES,
        path: 0,
        effect: 0,
        healthy: 0,
        missing: 0,
        wet: None,
        delta: [0; 2],
        last: [0; 2],
    };

    fn configure(&mut self, generation: u64, frames: usize) {
        if self.generation == generation {
            return;
        }
        self.generation = generation;
        self.frames = frames;
        self.healthy = 0;
        self.missing = 0;
        self.wet = None;
        for slot in &mut self.input {
            slot.start = u64::MAX;
        }
    }

    fn capture(
        &mut self,
        start: u64,
        samples: &[i32],
        channels: usize,
        mut publish: impl FnMut(Input),
    ) {
        for (i, frame) in samples.chunks_exact(channels).enumerate() {
            let at = start + i as u64;
            let offset = at as usize % self.frames;
            let slot = &mut self.input[block_index(at, self.frames)];
            if offset == 0 {
                slot.start = at;
                slot.filled = 0;
            }
            if slot.start == at - offset as u64 && slot.filled == offset {
                slot.pcm[offset] = [(frame[0] >> 16) as i16, (frame[1] >> 16) as i16];
                slot.filled += 1;
                if slot.filled == self.frames {
                    publish(*slot);
                }
            }
        }
    }

    fn render(
        &mut self,
        active: bool,
        start: u64,
        samples: &mut [i32],
        channels: usize,
        mut returned: impl FnMut(u64) -> Option<Block>,
    ) -> (bool, u32) {
        const HEALTHY_BLOCKS: usize = 6;
        const OUTAGE_FRAMES: usize = 6_615; // 150 ms at 44.1 kHz.
        let mut mirrored = false;
        let mut missed = 0;
        for (i, frame) in samples.chunks_exact_mut(channels).enumerate() {
            let source = if active {
                (start + i as u64).checked_sub(delay(self.frames))
            } else {
                None
            };
            let audio =
                source.and_then(|source| {
                    let offset = source as usize % self.frames;
                    let slot = &self.input[block_index(source, self.frames)];
                    (slot.start == source - offset as u64 && slot.filled == self.frames)
                        .then_some((source, offset, slot.pcm[offset]))
                });
            if let Some((source, 0, _)) = audio {
                self.wet = returned(source);
                if self.wet.is_some() {
                    self.healthy = (self.healthy + 1).min(HEALTHY_BLOCKS);
                    self.missing = 0;
                } else {
                    self.healthy = 0;
                    self.missing = (self.missing + self.frames).min(OUTAGE_FRAMES);
                    missed += u32::from(self.path != 0);
                }
            }
            let stay_delayed =
                audio.is_some() && self.path == ROUTE_FADE && self.missing < OUTAGE_FRAMES;
            if stay_delayed || (audio.is_some() && self.healthy == HEALTHY_BLOCKS) {
                self.path = (self.path + 1).min(ROUTE_FADE);
            } else {
                self.path = (self.path - 1).max(0);
            }
            if self.path == 0 {
                continue;
            }
            mirrored = true;
            if let Some((_, offset, dry)) = audio {
                let dry = dry.map(|sample| i32::from(sample) << 16);
                let wet = self.wet.as_ref().map(|block| block[offset]);
                if let Some(wet) = wet {
                    self.effect = (self.effect + 1).min(FADE);
                    for ch in 0..2 {
                        self.delta[ch] = i64::from(i32::from(wet[ch]) << 16) - i64::from(dry[ch]);
                    }
                } else {
                    self.effect = (self.effect - 1).max(0);
                }
                for ch in 0..2 {
                    let wet = i64::from(dry[ch]) + self.delta[ch] * self.effect / FADE;
                    self.last[ch] = wet.clamp(i64::from(i32::MIN), i64::from(i32::MAX)) as i32;
                }
            }
            for (out, processed) in frame[..2].iter_mut().zip(self.last) {
                *out = blend(*out, processed, self.path);
            }
        }
        (mirrored, missed)
    }
}

fn blend(dry: i32, wet: i32, gain: i64) -> i32 {
    (i64::from(dry) + (i64::from(wet) - i64::from(dry)) * route_gain(gain) / ROUTE_ONE) as i32
}

#[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
mod device {
    use super::*;
    use crate::pad_audio::AudioSocket;
    use crate::returns::{MirrorRead, StereoMirror};
    use std::{
        io,
        net::TcpStream,
        os::fd::{AsRawFd, FromRawFd, OwnedFd},
        sync::{
            Mutex, OnceLock,
            atomic::{
                AtomicBool, AtomicU32, AtomicU64,
                Ordering::{Acquire, Relaxed, Release},
            },
        },
        time::{Duration, Instant},
    };
    use tungstenite::{Error, Message, protocol::WebSocketConfig};

    static BLOCK_FRAMES: AtomicU32 = AtomicU32::new(0);
    static SENT: AtomicU32 = AtomicU32::new(0);
    static RETURNED: AtomicU32 = AtomicU32::new(0);
    static MISSED_DEADLINE: AtomicU32 = AtomicU32::new(0);
    static CAPTURE_BUSY: AtomicU32 = AtomicU32::new(0);
    static PLAYOUT_MISSES: AtomicU32 = AtomicU32::new(0);
    static GENERATION: AtomicU64 = AtomicU64::new(0);
    static CURSOR: AtomicU64 = AtomicU64::new(0);
    static OWNER: AtomicBool = AtomicBool::new(false);
    static CAPTURING: AtomicBool = AtomicBool::new(false);
    static MIRRORING: AtomicBool = AtomicBool::new(false);
    // Each direction has its own slots. Packet encoding, decoding and socket I/O
    // run on the network worker and never own a lock needed by the audio thread.
    static DRY: [Mutex<Input>; SLOTS] = [const { Mutex::new(Input::EMPTY) }; SLOTS];
    static WET: [Mutex<Input>; SLOTS] = [const { Mutex::new(Input::EMPTY) }; SLOTS];
    static PUBLISHED_END: AtomicU64 = AtomicU64::new(0);
    static PLAYED: AtomicU32 = AtomicU32::new(0);
    static READ_BUSY: AtomicU32 = AtomicU32::new(0);
    static ANALOG: Mutex<Monitor> = Mutex::new(Monitor::DRY);
    static MIRROR: OnceLock<StereoMirror> = OnceLock::new();
    static WAKE: OnceLock<OwnedFd> = OnceLock::new();
    static USB: Mutex<MirrorRead> = Mutex::new(MirrorRead::new());

    pub(crate) fn mirroring() -> bool {
        MIRRORING.load(Acquire)
    }

    pub(crate) fn stats() -> serde_json::Value {
        let frames = BLOCK_FRAMES.load(Relaxed);
        serde_json::json!({
            "active": CAPTURING.load(Acquire),
            "blockFrames": frames,
            "bufferFrames": delay(frames as usize),
            "sent": SENT.load(Relaxed),
            "onTime": RETURNED.load(Relaxed),
            "lateOrInvalid": MISSED_DEADLINE.load(Relaxed),
            "captureBusy": CAPTURE_BUSY.load(Relaxed),
            "playoutBusy": READ_BUSY.load(Relaxed),
            "playoutMisses": PLAYOUT_MISSES.load(Relaxed),
            "usbUnderruns": MIRROR.get().map(StereoMirror::underruns)
        })
    }

    pub(crate) fn install() {
        MIRROR.get_or_init(StereoMirror::new);
        let fd = unsafe { libc::eventfd(0, libc::EFD_CLOEXEC | libc::EFD_NONBLOCK) };
        if fd >= 0 {
            let _ = WAKE.set(unsafe { OwnedFd::from_raw_fd(fd) });
        }
    }

    pub(crate) fn output(
        sink: usize,
        samples: &mut [i32],
        channels: usize,
        frame: u64,
        written: usize,
    ) {
        let Some(mirror) = MIRROR.get() else { return };
        let mirroring = MIRRORING.load(Acquire);
        if sink == 1 {
            if let Ok(mut cursor) = USB.try_lock() {
                cursor.replace(mirror, samples, written, mirroring);
            }
            return;
        }
        let capturing = CAPTURING.load(Acquire);
        if !capturing && !mirroring {
            return;
        }
        let Ok(mut monitor) = ANALOG.try_lock() else {
            return;
        };
        let mut complete = false;
        if capturing {
            let frames = BLOCK_FRAMES.load(Relaxed) as usize;
            monitor.configure(GENERATION.load(Relaxed), frames);
            CURSOR.store(frame + (samples.len() / channels) as u64, Release);
            monitor.capture(frame, samples, channels, |input| {
                if let Ok(mut slot) = DRY[block_index(input.start, frames)].try_lock() {
                    *slot = input;
                    PUBLISHED_END.store(input.start + frames as u64, Release);
                    complete = true;
                } else {
                    CAPTURE_BUSY.fetch_add(1, Relaxed);
                }
            });
        }
        let (active, misses) = monitor.render(capturing, frame, samples, channels, |source| {
            let frames = BLOCK_FRAMES.load(Relaxed) as usize;
            let Ok(slot) = WET[block_index(source, frames)].try_lock() else {
                READ_BUSY.fetch_add(1, Relaxed);
                return None;
            };
            if slot.start != source {
                return None;
            }
            PLAYED.store(sequence(source, frames), Relaxed);
            Some(slot.pcm)
        });
        if misses != 0 {
            PLAYOUT_MISSES.fetch_add(misses, Relaxed);
        }
        if complete && let Some(wake) = WAKE.get() {
            let one = 1u64;
            unsafe { libc::write(wake.as_raw_fd(), (&one as *const u64).cast(), 8) };
        }
        if active {
            mirror.publish(samples, channels);
        } else if mirroring {
            mirror.invalidate();
        }
        MIRRORING.store(active, Release);
    }

    pub(crate) fn connect(
        stream: TcpStream,
        short: bool,
        fast: bool,
        stamp_frames: bool,
    ) -> io::Result<()> {
        if OWNER
            .compare_exchange(false, true, Acquire, Acquire)
            .is_err()
        {
            return Err(io::Error::other("Master already connected"));
        }
        struct ReleaseStream;
        impl Drop for ReleaseStream {
            fn drop(&mut self) {
                CAPTURING.store(false, Release);
                OWNER.store(false, Release);
            }
        }
        let _owner = ReleaseStream;
        stream.set_nodelay(true)?;
        let config = WebSocketConfig::default()
            .read_buffer_size(4096)
            .write_buffer_size(0)
            .max_message_size(Some(PACKET))
            .max_frame_size(Some(PACKET));
        stream.set_read_timeout(Some(Duration::from_millis(500)))?;
        stream.set_write_timeout(Some(Duration::from_millis(100)))?;
        let socket = AudioSocket {
            stream,
            event_driven: false,
        };
        let mut ws =
            tungstenite::accept_with_config(socket, Some(config)).map_err(io::Error::other)?;
        ws.get_mut()
            .stream
            .set_read_timeout(Some(Duration::from_millis(2)))?;
        let wake = WAKE.get();
        ws.get_mut().event_driven = wake.is_some();
        let frames = if fast {
            FAST
        } else if short {
            SHORT
        } else {
            FRAMES
        };
        let mut stream = Stream {
            frames,
            ..Stream::EMPTY
        };
        for slot in &WET {
            slot.lock()
                .map_err(|_| io::Error::other("Master return slot failed"))?
                .start = u64::MAX;
        }
        let mut next_source = None;
        PUBLISHED_END.store(0, Release);
        BLOCK_FRAMES.store(frames as u32, Relaxed);
        for counter in [
            &SENT,
            &RETURNED,
            &MISSED_DEADLINE,
            &CAPTURE_BUSY,
            &PLAYOUT_MISSES,
            &READ_BUSY,
            &PLAYED,
        ] {
            counter.store(0, Relaxed);
        }
        GENERATION.fetch_add(1, Relaxed);
        CAPTURING.store(true, Release);
        let mut packet = [0; PACKET];
        let mut heard = Instant::now();
        while heard.elapsed() < Duration::from_secs(3) {
            let end = PUBLISHED_END.load(Acquire);
            if end != 0 {
                let quantum = frames as u64;
                let mut start = next_source
                    .unwrap_or(end - quantum)
                    .max(end.saturating_sub(delay(frames)));
                while start < end {
                    let slot = DRY[block_index(start, frames)]
                        .lock()
                        .map_err(|_| io::Error::other("Master capture slot failed"))?;
                    if slot.start == start {
                        stream.publish(*slot);
                    }
                    start += quantum;
                }
                next_source = Some(end);
            }
            stream.ack = PLAYED.load(Relaxed);
            let outgoing = stream.send(CURSOR.load(Acquire), &mut packet);
            if let Some((length, frame)) = outgoing {
                let mut wire = Vec::with_capacity(length + if stamp_frames { 8 } else { 0 });
                wire.extend_from_slice(&packet[..length]);
                if stamp_frames {
                    wire.extend_from_slice(&frame.to_le_bytes());
                }
                ws.send(Message::Binary(wire.into()))
                    .map_err(io::Error::other)?;
                SENT.fetch_add(1, Relaxed);
            }
            match ws.read() {
                Ok(Message::Binary(bytes)) => {
                    let start = stream.receive(CURSOR.load(Acquire), &bytes);
                    if let Some(start) = start {
                        let index = block_index(start, frames);
                        let mut slot = WET[index]
                            .lock()
                            .map_err(|_| io::Error::other("Master return slot failed"))?;
                        slot.start = start;
                        slot.pcm = stream.slots[index].wet;
                    }
                    let on_time = start.is_some();
                    let valid = stream.valid_length(bytes.len());
                    if valid {
                        heard = Instant::now();
                        let counter = if on_time { &RETURNED } else { &MISSED_DEADLINE };
                        counter.fetch_add(1, Relaxed);
                    }
                }
                Ok(Message::Ping(_)) => ws.flush().map_err(io::Error::other)?,
                Ok(Message::Pong(_)) => {}
                Err(Error::Io(error))
                    if matches!(
                        error.kind(),
                        io::ErrorKind::WouldBlock | io::ErrorKind::TimedOut
                    ) =>
                {
                    if outgoing.is_none()
                        && let Some(wake) = wake
                    {
                        ws.get_ref().wait(wake)?;
                    }
                }
                Ok(Message::Close(_)) | Err(Error::ConnectionClosed | Error::AlreadyClosed) => {
                    break;
                }
                _ => return Err(io::Error::other("Invalid Master audio message")),
            }
        }
        Ok(())
    }
}

#[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
pub(crate) use device::{connect, install, mirroring, output, stats};

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn fast_master_keeps_four_periods_and_sets_a_distinct_header() {
        let mut stream = Stream {
            frames: FAST,
            ..Stream::EMPTY
        };
        let mut monitor = Monitor::DRY;
        monitor.configure(1, FAST);
        let mut packet = [0; PACKET];
        assert_eq!(delay(FAST), 512);
        monitor.capture(0, &[0; FAST * 2], 2, |input| stream.publish(input));
        assert_eq!(stream.send(FAST as u64, &mut packet), Some((8, 0)));
        assert_eq!(
            u32::from_le_bytes(packet[4..8].try_into().unwrap()),
            COMPACT | SHORT_PCM | FAST_PCM
        );
        assert_eq!(stream.receive(512, &packet[..8]), Some(0));
    }

    #[test]
    fn short_blocks_advertise_the_quantum_and_keep_silent_returns() {
        let mut stream = Stream {
            frames: SHORT,
            ..Stream::EMPTY
        };
        let mut monitor = Monitor::DRY;
        monitor.configure(1, SHORT);
        let mut packet = [0; PACKET];
        assert_eq!(delay(SHORT), 768);
        monitor.capture(0, &[0; SHORT * 2], 2, |input| stream.publish(input));
        assert_eq!(stream.send(SHORT as u64, &mut packet), Some((8, 0)));
        assert_eq!(
            u32::from_le_bytes(packet[4..8].try_into().unwrap()),
            COMPACT | SHORT_PCM
        );
        assert_eq!(stream.receive(SHORT as u64, &packet[..8]), Some(0));
        monitor.capture(SHORT as u64, &[1 << 16; SHORT * 2], 2, |input| {
            stream.publish(input)
        });
        let full = 8 + SHORT * 4;
        assert_eq!(
            stream.send((2 * SHORT) as u64, &mut packet),
            Some((full, SHORT as u64))
        );
        assert_eq!(
            stream.receive((2 * SHORT) as u64, &packet[..full]),
            Some(SHORT as u64)
        );
    }

    #[test]
    fn a_missed_return_uses_the_same_delayed_dry_samples() {
        let mut stream = Stream::EMPTY;
        let mut monitor = Monitor::DRY;
        monitor.configure(1, FRAMES);
        let mut packet = [0; PACKET];
        let input = |block| [((2000 + block) << 16), -1000 << 16].repeat(FRAMES);
        for block in 0..10_u64 {
            let cursor = block * FRAMES as u64;
            let mut out = input(block as i32);
            monitor.capture(cursor, &out, 2, |input| stream.publish(input));
            if block >= 9 {
                out.fill(0);
            }
            let (_, misses) = monitor.render(true, cursor, &mut out, 2, |source| {
                stream.take_return(source)
            });
            if block == 8 {
                assert_eq!(&out[out.len() - 2..], &[600 << 16, -400 << 16]);
                assert_eq!(stream.ack, 6);
            }
            if block == 9 {
                assert_eq!(misses, 1);
                assert_eq!(&out[out.len() - 2..], &[(2006 << 16), -1000 << 16]);
            }
            let end = cursor + FRAMES as u64;
            assert_eq!(stream.send(end, &mut packet), Some((PACKET, cursor)));
            if block < 6 {
                for (bytes, sample) in packet[8..]
                    .chunks_exact_mut(2)
                    .zip([600_i16, -400].into_iter().cycle())
                {
                    bytes.copy_from_slice(&sample.to_le_bytes());
                }
                assert_eq!(stream.receive(end, &packet), Some(cursor));
                assert!(stream.receive(end, &packet).is_none());
            }
        }
        let cursor = 10 * FRAMES as u64;
        packet[..4].copy_from_slice(&7_u32.to_le_bytes());
        assert!(stream.receive(cursor, &packet).is_none());
        let mut out = [0; FRAMES * 2];
        monitor.render(false, cursor, &mut out, 2, |_| None);
        assert_eq!(&out[out.len() - 2..], &[0, 0]);
    }
}
