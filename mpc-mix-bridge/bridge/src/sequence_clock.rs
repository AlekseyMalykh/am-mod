use mpc_sample_sdk::{hook::HookEngine, image};
use serde::Serialize;
use std::sync::{
    Mutex,
    atomic::{
        AtomicUsize,
        Ordering::{Acquire, Release},
    },
};
use std::time::Instant;

const GET_POSITION: usize = 0x25de490;
const LOOP_START_GETTER: usize = 0x2611520;
const LOOP_END_GETTER: usize = 0x2611530;
const PLAYING_GETTER: usize = 0x15de9f0;

static ORIGINAL: AtomicUsize = AtomicUsize::new(0);
static LAST: Mutex<Option<(Instant, Position)>> = Mutex::new(None);

#[derive(Clone, Copy, Serialize)]
#[serde(rename_all = "camelCase")]
pub(crate) struct Position {
    pub sequence: u32,
    pub pulse: i64,
    pub frame: u64,
    pub loop_start: i64,
    pub loop_end: i64,
    pub looping: bool,
    pub playing: bool,
    pub beats_per_bar: u32,
    pub pulses_per_beat: u32,
    pub pulses_per_second: f64,
    pub age_ms: f64,
}

pub(crate) fn read() -> Option<Position> {
    let (at, mut value) = (*LAST.lock().ok()?)?;
    value.age_ms = at.elapsed().as_secs_f64() * 1000.0;
    (value.age_ms <= 400.0).then_some(value)
}

pub(crate) fn install() {
    let Some(fw) = image::Firmware::find() else {
        return;
    };
    let expected = [
        0xd503245f, 0xf9421002, 0xaa0003e1, 0xf943dc00, 0xf9409800, 0xb4000062, 0xf9433c21,
        0x8b010000,
    ];
    if expected
        .iter()
        .enumerate()
        .any(|(i, word)| image::read_u32(fw.addr(GET_POSITION + 4 * i)) != Some(*word))
    {
        return;
    }
    let result = (|| {
        let mut hooks = HookEngine::new(fw)?;
        let getter = unsafe { hooks.prepare(GET_POSITION, observe as *const () as usize) }?;
        hooks.seal()?;
        ORIGINAL.store(getter, Release);
        hooks.commit()
    })();
    eprintln!("MPC sequence clock: {result:?}");
}

unsafe extern "C" fn observe(owner: usize) -> i64 {
    let getter = unsafe {
        std::mem::transmute::<usize, unsafe extern "C" fn(usize) -> i64>(ORIGINAL.load(Acquire))
    };
    let pulse = unsafe { getter(owner) };
    if let Some(position) = position(owner, pulse) {
        publish(position);
    }
    pulse
}

fn position(owner: usize, pulse: i64) -> Option<Position> {
    let project = image::read_pointer(owner + 0x3c8)?;
    let sequence_ptr = image::read_pointer(project + 0x1c8)?;
    let sequence = image::read_u32(sequence_ptr + 0x480)?;
    let timeline = image::read_pointer(owner + 0x7b8)?;
    let table = image::read_pointer(timeline)?;
    let base = image::base();
    if image::read_pointer(table + 0x28)? != base + LOOP_START_GETTER
        || image::read_pointer(table + 0x30)? != base + LOOP_END_GETTER
        || image::read_pointer(table + 0x18)? != base + PLAYING_GETTER
    {
        return None;
    }
    let loop_data = image::read_pointer(timeline + 0x258)?;
    let loop_start = image::read_u64(loop_data + 0x58)? as i64;
    let loop_end = image::read_u64(loop_data + 0xb0)? as i64;
    let looping = image::read_u32(loop_data + 0x108)? & 0xff != 0;
    let playing = image::read_u32(timeline + 0x1f0)? & 0xff != 0;
    let timing = image::read_pointer(owner + 0x5c0)?;
    let beats_per_bar = image::read_u32(timing + 0xe0)?;
    let pulses_per_beat = image::read_u32(timing + 0xe4)?;
    if sequence >= 128
        || !(1..=32).contains(&beats_per_bar)
        || ![120, 240, 480, 960, 1920, 3840].contains(&pulses_per_beat)
        || !(0..loop_end).contains(&loop_start)
        || !(0..=loop_end).contains(&pulse)
        || loop_end > 960 * 32 * 128
    {
        return None;
    }
    Some(Position {
        sequence,
        pulse,
        frame: crate::pad_audio::capture_frame(),
        loop_start,
        loop_end,
        playing,
        looping,
        beats_per_bar,
        pulses_per_beat,
        pulses_per_second: 0.0,
        age_ms: 0.0,
    })
}

fn publish(mut next: Position) {
    let Ok(mut last) = LAST.try_lock() else {
        return;
    };
    let now = Instant::now();
    if let Some((at, before)) = *last
        && before.sequence == next.sequence
        && now.duration_since(at).as_secs_f64() <= 0.4
    {
        next.pulses_per_second = before.pulses_per_second;
        if before.playing && next.playing && next.frame > before.frame {
            let pulses = next.pulse - before.pulse;
            let rate = pulses as f64 * 44100.0 / (next.frame - before.frame) as f64;
            if (480.0..=4800.0).contains(&rate) {
                next.pulses_per_second = if next.pulses_per_second > 0.0 {
                    0.75 * next.pulses_per_second + 0.25 * rate
                } else {
                    rate
                };
            }
        }
    }
    *last = Some((now, next));
}
