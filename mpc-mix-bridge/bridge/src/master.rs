use serde::Deserialize;
use std::{
    sync::{
        Mutex,
        atomic::{AtomicBool, AtomicU8, Ordering},
    },
    time::{Duration, Instant},
};

const BANDS: usize = 24;
const FADE: usize = 128;
const PCM_SCALE: f64 = 2147483648.0;
const LEASE: Duration = Duration::from_millis(1000);
const SPECTRUM_FRAMES: usize = 2048;
const SPECTRUM_LEASE: Duration = Duration::from_millis(240);

#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub(crate) struct Request {
    pub session_id: String,
    enabled: bool,
    level_db: f64,
    eq_bypass: bool,
    bands: Vec<Band>,
}

#[derive(Clone, Copy, Deserialize, PartialEq)]
enum Shape {
    Bell,
    #[serde(rename = "Low shelf")]
    LowShelf,
    #[serde(rename = "High shelf")]
    HighShelf,
    #[serde(rename = "Low pass")]
    LowPass,
    #[serde(rename = "High pass")]
    HighPass,
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
struct Band {
    hz: f64,
    db: f64,
    q: f64,
    #[serde(rename = "type")]
    shape: Shape,
}

type Coefficients = [f64; 5];

impl Band {
    fn valid(&self) -> bool {
        (20.0..=20000.0).contains(&self.hz)
            && (-12.0..=12.0).contains(&self.db)
            && (0.3..=6.0).contains(&self.q)
    }

    fn coefficients(&self) -> Coefficients {
        // Match the static EQ response drawn by MPC Mix at 44.1 kHz.
        let w = std::f64::consts::TAU * self.hz / 44100.0;
        let (sin, c) = w.sin_cos();
        let a = 10.0_f64.powf(self.db / 40.0);
        let alpha = sin / (2.0 * self.q);
        let (sum, diff, k) = (a + 1.0, a - 1.0, 2.0 * a.sqrt() * alpha);
        let [b0, b1, b2, a0, a1, a2] = match self.shape {
            Shape::Bell => [
                1.0 + alpha * a,
                -2.0 * c,
                1.0 - alpha * a,
                1.0 + alpha / a,
                -2.0 * c,
                1.0 - alpha / a,
            ],
            Shape::LowShelf => [
                a * (sum - diff * c + k),
                2.0 * a * (diff - sum * c),
                a * (sum - diff * c - k),
                sum + diff * c + k,
                -2.0 * (diff + sum * c),
                sum + diff * c - k,
            ],
            Shape::HighShelf => [
                a * (sum + diff * c + k),
                -2.0 * a * (diff + sum * c),
                a * (sum + diff * c - k),
                sum - diff * c + k,
                2.0 * (diff - sum * c),
                sum - diff * c - k,
            ],
            Shape::LowPass => [
                (1.0 - c) / 2.0,
                1.0 - c,
                (1.0 - c) / 2.0,
                1.0 + alpha,
                -2.0 * c,
                1.0 - alpha,
            ],
            Shape::HighPass => [
                (1.0 + c) / 2.0,
                -(1.0 + c),
                (1.0 + c) / 2.0,
                1.0 + alpha,
                -2.0 * c,
                1.0 - alpha,
            ],
        };
        [b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0]
    }
}

#[derive(Clone, Copy, PartialEq)]
struct Program {
    gain: f64,
    filters: [Coefficients; BANDS],
    count: usize,
}

impl Program {
    const DRY: Self = Self {
        gain: 1.0,
        filters: [[0.0; 5]; BANDS],
        count: 0,
    };

    fn from_request(request: &Request) -> Option<Self> {
        if !(-60.0..=12.0).contains(&request.level_db)
            || request.bands.len() > BANDS
            || !request.bands.iter().all(Band::valid)
        {
            return None;
        }
        let mut program = Self::DRY;
        if request.enabled {
            program.gain = if request.level_db <= -60.0 {
                0.0
            } else {
                10.0_f64.powf(request.level_db / 20.0)
            };
            if !request.eq_bypass {
                for band in request
                    .bands
                    .iter()
                    .filter(|b| b.db != 0.0 || matches!(b.shape, Shape::LowPass | Shape::HighPass))
                {
                    program.filters[program.count] = band.coefficients();
                    program.count += 1;
                }
            }
        }
        Some(program)
    }
}

#[derive(Clone, Copy)]
struct Processor {
    program: Program,
    history: [[[f64; 2]; 2]; BANDS],
}

impl Processor {
    const DRY: Self = Self {
        program: Program::DRY,
        history: [[[0.0; 2]; 2]; BANDS],
    };

    fn change(&mut self, program: Program, mut last_input: [f64; 2]) {
        for (index, c) in program.filters[..program.count].iter().enumerate() {
            let [b0, b1, b2, a1, a2] = *c;
            let dc = (b0 + b1 + b2) / (1.0 + a1 + a2);
            for (ch, x) in last_input.iter_mut().enumerate() {
                let y = *x * dc;
                if index >= self.program.count || *c != self.program.filters[index] {
                    self.history[index][ch] = [y - b0 * *x, b2 * *x - a2 * y];
                }
                *x = y;
            }
        }
        self.program = program;
    }

    fn stereo(&mut self, mut samples: [f64; 2]) -> [f64; 2] {
        for (c, state) in self.program.filters[..self.program.count]
            .iter()
            .zip(&mut self.history)
        {
            let [b0, b1, b2, a1, a2] = *c;
            for (x, z) in samples.iter_mut().zip(state) {
                let y = b0 * *x + z[0];
                *z = [b1 * *x - a1 * y + z[1], b2 * *x - a2 * y];
                *x = y;
            }
        }
        samples.map(|x| x * self.program.gain)
    }

    fn clear_denormals(&mut self) {
        for value in self.history[..self.program.count]
            .iter_mut()
            .flatten()
            .flatten()
        {
            if value.abs() < 1e-20 {
                *value = 0.0;
            }
        }
    }
}

struct Output {
    current: Processor,
    previous: Processor,
    last_input: [f64; 2],
    fade: usize,
    goal: Program,
    deadline: Option<Instant>,
}

impl Output {
    const DRY: Self = Self {
        current: Processor::DRY,
        previous: Processor::DRY,
        last_input: [0.0; 2],
        fade: 0,
        goal: Program::DRY,
        deadline: None,
    };

    fn render(&mut self, samples: &mut [i32], channels: usize, goal: Program) {
        if self.fade == 0 && self.current.program != goal {
            self.previous = self.current;
            self.current.change(goal, self.last_input);
            self.fade = FADE;
        }
        for frame in samples.chunks_exact_mut(channels) {
            let input = [
                f64::from(frame[0]) / PCM_SCALE,
                f64::from(frame[1]) / PCM_SCALE,
            ];
            self.last_input = input;
            let mut wet = self.current.stereo(input);
            if self.fade != 0 {
                let dry = self.previous.stereo(input);
                self.fade -= 1;
                let mix = (FADE - self.fade) as f64 / FADE as f64;
                wet = [
                    dry[0] + (wet[0] - dry[0]) * mix,
                    dry[1] + (wet[1] - dry[1]) * mix,
                ];
            }
            for (out, x) in frame.iter_mut().zip(wet) {
                *out = (x * PCM_SCALE).round() as i32;
            }
        }
        self.current.clear_denormals();
        if self.fade != 0 {
            self.previous.clear_denormals();
        }
    }
}

// Output callbacks never wait for the control thread or for the other endpoint.
static CONTROL: Mutex<(Program, Option<Instant>)> = Mutex::new((Program::DRY, None));
static OUTPUTS: [Mutex<Output>; 2] = [const { Mutex::new(Output::DRY) }; 2];
static ACTIVE: AtomicU8 = AtomicU8::new(0);
static WATCHING: AtomicBool = AtomicBool::new(false);
static SPECTRUM: Mutex<Spectrum> = Mutex::new(Spectrum {
    until: None,
    frames: 0,
    pcm: [0; 4 * SPECTRUM_FRAMES],
});

struct Spectrum {
    until: Option<Instant>,
    frames: usize,
    pcm: [i16; 4 * SPECTRUM_FRAMES],
}

impl Spectrum {
    fn copy(&mut self, samples: &[i32], channels: usize, count: usize, after: bool) {
        let start = 2 * self.frames + if after { 2 * SPECTRUM_FRAMES } else { 0 };
        for (pair, stereo) in self.pcm[start..start + 2 * count]
            .chunks_exact_mut(2)
            .zip(samples.chunks_exact(channels))
        {
            pair[0] = (stereo[0] >> 16) as i16;
            pair[1] = (stereo[1] >> 16) as i16;
        }
    }
}

pub(crate) fn take_spectrum() -> Option<Vec<u8>> {
    let mut spectrum = SPECTRUM.lock().ok()?;
    let now = Instant::now();
    if spectrum.until.is_none_or(|until| now >= until) {
        spectrum.frames = 0;
    }
    spectrum.until = Some(now + SPECTRUM_LEASE);
    WATCHING.store(true, Ordering::Release);
    if spectrum.frames != SPECTRUM_FRAMES {
        return None;
    }
    let pcm = spectrum.pcm;
    spectrum.frames = 0;
    drop(spectrum);
    Some(pcm.into_iter().flat_map(i16::to_le_bytes).collect())
}

pub(crate) fn update(request: &Request) -> Option<()> {
    let program = Program::from_request(request)?;
    let mut control = CONTROL.lock().ok()?;
    let now = Instant::now();
    *control = (program, (program != Program::DRY).then_some(now + LEASE));
    if program != Program::DRY {
        ACTIVE.store(0b11, Ordering::Release);
    }
    Some(())
}

pub(crate) fn process(sink: usize, samples: &mut [i32], channels: usize) {
    if sink == 0
        && WATCHING.load(Ordering::Acquire)
        && let Ok(mut spectrum) = SPECTRUM.try_lock()
    {
        if spectrum.until.is_none_or(|until| Instant::now() >= until) {
            WATCHING.store(false, Ordering::Release);
        } else if spectrum.frames < SPECTRUM_FRAMES {
            let count = (SPECTRUM_FRAMES - spectrum.frames).min(samples.len() / channels);
            spectrum.copy(samples, channels, count, false);
            process_output(sink, samples, channels);
            spectrum.copy(samples, channels, count, true);
            spectrum.frames += count;
            return;
        }
    }
    process_output(sink, samples, channels);
}

fn process_output(sink: usize, samples: &mut [i32], channels: usize) {
    let bit = 1 << sink;
    if ACTIVE.load(Ordering::Acquire) & bit == 0 {
        return;
    }
    let Ok(mut output) = OUTPUTS[sink].try_lock() else {
        return;
    };
    if let Ok(control) = CONTROL.try_lock() {
        (output.goal, output.deadline) = *control;
        // Clearing under the control lock cannot erase a newly renewed lease.
        if control.1.is_none_or(|until| Instant::now() >= until)
            && output.current.program == Program::DRY
            && output.fade == 0
        {
            ACTIVE.fetch_and(!bit, Ordering::Release);
            return;
        }
    }
    let goal = if output.deadline.is_some_and(|until| Instant::now() < until) {
        output.goal
    } else {
        Program::DRY
    };
    output.render(samples, channels, goal);
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn master_level_fades_back_to_the_exact_native_samples() {
        let mut engine = Output::DRY;
        let mut audio = [0; FADE * 4];
        for pair in audio.chunks_exact_mut(2) {
            pair.copy_from_slice(&[800_000_000, -400_000_000]);
        }
        engine.render(
            &mut audio,
            2,
            Program {
                gain: 0.5,
                ..Program::DRY
            },
        );
        assert_eq!(&audio[FADE * 2..FADE * 2 + 2], &[400_000_000, -200_000_000]);
        assert!(audio[0] > audio[20]);
        audio
            .chunks_exact_mut(2)
            .for_each(|pair| pair.copy_from_slice(&[800_000_000, -400_000_000]));
        engine.render(&mut audio, 2, Program::DRY);
        assert_eq!(&audio[FADE * 2..FADE * 2 + 2], &[800_000_000, -400_000_000]);
    }

    #[test]
    fn bell_has_the_configured_gain_and_preserves_channel_separation() {
        let request: Request = serde_json::from_str(r#"{"sessionId":"test","enabled":true,"levelDb":0,"eqBypass":false,"bands":[{"hz":1000,"db":-6,"q":1,"type":"Bell"}]}"#).unwrap();
        assert_eq!(request.session_id, "test");
        let program = Program::from_request(&request).unwrap();
        let mut output = Output::DRY;
        let mut frames = [0; 4410 * 2];
        for (i, frame) in frames.chunks_exact_mut(2).enumerate() {
            frame[0] = (1_000_000_000.0
                * (std::f64::consts::TAU * 1000.0 * i as f64 / 44100.0).sin())
            .round() as i32;
        }
        output.render(&mut frames, 2, program);
        let peak = frames[4410..].iter().step_by(2).copied().max().unwrap();
        assert!((500_000_000..503_000_000).contains(&peak));
        assert!(frames.iter().skip(1).step_by(2).all(|&x| x == 0));
    }

    #[test]
    fn expired_control_lease_restores_both_outputs() {
        let request: Request = serde_json::from_str(
            r#"{"sessionId":"test","enabled":true,"levelDb":-60,"eqBypass":true,"bands":[]}"#,
        )
        .unwrap();
        update(&request).unwrap();
        for sink in 0..2 {
            let mut frames = [1000; FADE * 4];
            process(sink, &mut frames, 2);
            assert_eq!(frames[FADE * 2], 0);
        }
        CONTROL.lock().unwrap().1 = Some(Instant::now());
        for sink in 0..2 {
            let mut frames = [1000; FADE * 4];
            process(sink, &mut frames, 2);
            assert_eq!(frames[FADE * 2], 1000);
            process(sink, &mut frames, 2);
        }
        assert_eq!(ACTIVE.load(Ordering::Acquire), 0);

        assert!(take_spectrum().is_none());
        let mut frames = [65536; 4 * SPECTRUM_FRAMES];
        process(0, &mut frames, 2);
        let pcm = take_spectrum().unwrap();
        assert_eq!(pcm.len(), 8 * SPECTRUM_FRAMES);
        assert!(pcm.chunks_exact(2).all(|pair| pair == [1, 0]));
    }

    #[test]
    fn four_channel_output_changes_only_the_master_pair() {
        let mut engine = Output::DRY;
        let mut frames = [1000; FADE * 8];
        engine.render(
            &mut frames,
            4,
            Program {
                gain: 0.0,
                ..Program::DRY
            },
        );
        assert_eq!(&frames[FADE * 4..FADE * 4 + 4], &[0, 0, 1000, 1000]);
    }

    #[test]
    fn spectrum_window_keeps_before_and_after_stereo_pairs_separate() {
        let mut spectrum = Spectrum {
            until: None,
            frames: 1,
            pcm: [0; 4 * SPECTRUM_FRAMES],
        };
        spectrum.copy(&[65536, -131072, 1, 2, 196608, -262144, 3, 4], 4, 2, false);
        spectrum.copy(&[0, -65536, 1, 2, 65536, -131072, 3, 4], 4, 2, true);
        assert_eq!(&spectrum.pcm[..6], &[0, 0, 1, -2, 3, -4]);
        let start = 2 * SPECTRUM_FRAMES;
        assert_eq!(&spectrum.pcm[start..start + 6], &[0, 0, 0, -1, 1, -2]);
    }
}
