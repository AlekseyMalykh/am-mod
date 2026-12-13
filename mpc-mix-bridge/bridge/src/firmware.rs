use crate::model::{MethodRequest, Pad, Peaks, Sample, Shared, Slice, Store, ZoomEdge};
use mpc_sample_sdk::{
    Mod, PaintEvent, image,
    platform::{pads, paths, sample, selection, slice},
};
use std::time::Duration;

struct Capture {
    identity: (usize, usize, u32, u16, u32),
    peaks: Peaks,
    memory: sample::Memory,
}

struct DiskWave {
    id: String,
    pad: usize,
    cancel: std::sync::Arc<std::sync::atomic::AtomicBool>,
    result: std::sync::mpsc::Receiver<Option<Vec<[f32; 2]>>>,
}

struct Completion {
    id: String,
    outcome: Result<(), &'static str>,
    path: Option<std::path::PathBuf>,
}

#[derive(Default)]
pub(crate) struct Chop {
    store: Option<Shared>,
    ids: [(usize, usize, u32, u16, u32); 16],
    generation: u64,
    inventory_scan: Option<(usize, Option<u8>, std::time::Instant)>,
    mixer_ids: Vec<((usize, usize, usize, usize, u32, u16, u32), u64)>,
    bank_names: Vec<Option<(usize, Option<String>)>>,
    samples: Vec<Pad>,
    capture: Option<Capture>,
    disk: Option<DiskWave>,
    detail: Option<(crate::wave::Request, crate::wave::Detail, u32)>,
    zoom_retried: bool,
    amp_retry: Option<(u8, std::time::Instant)>,
    #[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
    flatten_check: Option<crate::native_flatten::Job>,
    #[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
    sample_check: Option<(crate::smpl::Job, Vec<Option<bool>>)>,
    method_check: Option<(
        crate::model::MethodRequest,
        std::time::Instant,
        std::sync::mpsc::SyncSender<bool>,
    )>,
    detail_worker: Option<std::thread::JoinHandle<()>>,
    ui_page: Option<usize>,
    perform_screen: Option<[u8; 5]>,
    next_scan: Option<std::time::Instant>,
    button: Option<[u8; 16]>,
    completion: Option<Completion>,
    focus: Option<(u8, String)>,
    hit: Option<u8>,
    seen: u64,
}

static PAD_HIT: std::sync::atomic::AtomicU64 = std::sync::atomic::AtomicU64::new(0);

fn program_table(program: usize) -> Option<(usize, usize, usize)> {
    let start = image::read_pointer(program + image::abi_offset(0x2808, 0x28b0))?;
    let end = image::read_pointer(program + image::abi_offset(0x2810, 0x28b8))?;
    (start != 0 && end > start && (end - start) % 8 == 0 && (end - start) / 8 <= crate::PAD_COUNT)
        .then_some((program, start, end))
}

impl Chop {
    fn refresh_pads(
        &mut self,
        program: usize,
        start: usize,
        end: usize,
        index: Option<u8>,
        now: std::time::Instant,
        browser: bool,
    ) -> usize {
        let count = (end - start) / 8;
        let mut inventory = None;
        if self
            .inventory_scan
            .is_none_or(|(old, focus, next)| old != program || focus != index || now >= next)
        {
            for pad in count.max(16)..16 + self.mixer_ids.len() {
                crate::pad_audio::identify(pad, 0, 0);
                self.samples[pad].sample = None;
            }
            self.mixer_ids
                .resize(count.saturating_sub(16), Default::default());
            self.bank_names.resize(count, None);
            let mut budget = 4;
            let mut slots = Vec::with_capacity(count);
            let mut names = Vec::with_capacity(count);
            for (pad, cached) in self.bank_names.iter_mut().enumerate() {
                let empty = if image::read_u64(start + pad * 8) == Some(0) {
                    Some(true)
                } else {
                    pads::pad_is_empty(program, pad as i32)
                };
                slots.push(empty);
                let obj = (empty == Some(false))
                    .then(|| pads::sample_for_pad(program, pad as i32))
                    .flatten();
                if cached.as_ref().map(|(old, _)| *old) != obj {
                    *cached = None;
                }
                if let Some(obj) = obj
                    && cached.is_none()
                    && budget > 0
                {
                    budget -= 1;
                    let name = sample::geometry(obj)
                        .and_then(|(frames, _, _)| paths::from_object(obj, frames))
                        .and_then(|p| {
                            p.file_stem()?
                                .to_str()
                                .map(|s| s.chars().take(120).collect())
                        });
                    *cached = Some((obj, name));
                }
                let name = cached.as_ref().and_then(|(_, name)| name.clone());
                if pad >= 16 {
                    let identity = &mut self.mixer_ids[pad - 16];
                    if let Some((obj, (frames, channels, rate))) =
                        obj.and_then(|o| Some((o, sample::geometry(o)?)))
                        && let Some(instrument) =
                            image::read_pointer(start + pad * 8).filter(|v| *v != 0)
                    {
                        let geometry = (
                            program,
                            instrument,
                            obj,
                            sample::memory(obj).map_or(0, |m| m.buffer),
                            frames,
                            channels,
                            rate,
                        );
                        if identity.0 != geometry {
                            self.generation += 1;
                            *identity = (geometry, self.generation);
                            crate::pad_audio::identify(pad, instrument, self.generation);
                            self.samples[pad].sample = Some(Sample {
                                id: format!("sample-{}", identity.1),
                                name: name.clone().unwrap_or_else(|| {
                                    format!(
                                        "{}{:02} · live sample",
                                        (b'A' + (pad / 16) as u8) as char,
                                        pad % 16 + 1
                                    )
                                }),
                                frames,
                                channels,
                                sample_rate: rate,
                                sample_points: None,
                                amp_env: None,
                                trim: None,
                                slices: vec![],
                                peaks: vec![],
                                waveform_status: "Select this pad on MPC".into(),
                            });
                        } else if let Some(name) = &name
                            && let Some(sample) = &mut self.samples[pad].sample
                            && sample.name != *name
                        {
                            sample.name.clone_from(name);
                        }
                    } else if identity.1 != 0 {
                        *identity = Default::default();
                        crate::pad_audio::identify(pad, 0, 0);
                        self.samples[pad].sample = None;
                    }
                }
                names.push(name);
            }
            inventory = Some((slots, names));
        }
        for pad in 0..16 {
            let object = pads::sample_for_pad(program, pad as i32).unwrap_or(0);
            let geometry = sample::geometry(object);
            let Some((frames, channels, rate)) = geometry else {
                crate::pad_audio::identify(pad, 0, 0);
                self.ids[pad] = (0, 0, 0, 0, 0);
                self.samples[pad].sample = None;
                continue;
            };
            let buffer = sample::memory(object).map_or(0, |memory| memory.buffer);
            let identity = (object, buffer, frames, channels, rate);
            if self.ids[pad] != identity {
                self.generation += 1;
                let instrument = (pad < count)
                    .then(|| image::read_pointer(start + 8 * pad))
                    .flatten()
                    .unwrap_or(0);
                crate::pad_audio::identify(pad, instrument, self.generation);
                self.ids[pad] = identity;
                self.samples[pad].sample = Some(Sample {
                    sample_points: None,
                    amp_env: None,
                    id: format!("sample-{}", self.generation),
                    name: paths::from_object(object, frames)
                        .and_then(|p| {
                            p.file_stem()?
                                .to_str()
                                .map(|n| n.chars().take(120).collect())
                        })
                        .unwrap_or_else(|| format!("A{:02} · live sample", pad + 1)),
                    frames,
                    channels,
                    sample_rate: rate,
                    trim: None,
                    slices: vec![],
                    peaks: vec![],
                    waveform_status: "Select this pad on MPC".into(),
                });
            }
        }
        if let Some(mut store) = self.store.as_ref().and_then(|s| s.try_lock().ok()) {
            if let Some((slots, names)) = inventory {
                store.instrument_inventory(index, slots, names);
                let interval = if browser { 150 } else { 350 };
                self.inventory_scan = Some((program, index, now + Duration::from_millis(interval)));
            }
            #[cfg(feature = "firmware-1-4")]
            if browser {
                store.publish_browser_pads(self.samples.clone());
            }
        }
        count
    }

    #[cfg(feature = "firmware-1-4")]
    fn read_browser_pads(&mut self, browser: usize) {
        let now = std::time::Instant::now();
        if self.next_scan.is_some_and(|next| now < next) {
            request_page_paint(browser);
            return;
        }
        let Some(page) = mpc_sample_sdk::platform::page::sample_page_behind_browser(browser) else {
            return;
        };
        request_page_paint(browser);
        self.next_scan = Some(now + Duration::from_millis(150));
        let Some(state) = selection::page_state(page) else {
            return;
        };
        let Some((program, start, end)) = selection::program(state).and_then(program_table) else {
            return;
        };
        let index = pads::pad_for_state(program, state).and_then(|n| u8::try_from(n).ok());
        self.refresh_pads(program, start, end, index, now, true);
    }
}

// Schedule the next callback from the live paint. JUCE coalesces the 1x1 invalidation.
fn request_page_paint(component: usize) {
    if let Some(repaint) = mpc_sample_sdk::draw::repaint_function() {
        unsafe { repaint(component, 0, (1u64 << 32) | 1) };
    }
}

fn read_perform(previous: Option<[u8; 5]>) -> Option<[u8; 5]> {
    type ReadPerform = unsafe extern "C" fn(*mut u8) -> libc::c_int;
    static READ: std::sync::OnceLock<Option<ReadPerform>> = std::sync::OnceLock::new();
    // ALSA already loaded this module; keep the symbol valid for the process.
    let read = READ.get_or_init(|| unsafe {
        let panel = libc::dlopen(
            c"/run/mpcmix/panel.so".as_ptr(),
            libc::RTLD_NOLOAD | libc::RTLD_NOW,
        );
        if panel.is_null() {
            return None;
        }
        let symbol = libc::dlsym(panel, c"mpcmix_perform_display_v3".as_ptr());
        let symbol = if symbol.is_null() {
            libc::dlsym(panel, c"mpcmix_perform_display_v2".as_ptr())
        } else {
            symbol
        };
        (!symbol.is_null()).then(|| std::mem::transmute::<*mut libc::c_void, ReadPerform>(symbol))
    });
    let read = read.as_ref()?;
    let mut surface = [0; 5];
    match unsafe { read(surface.as_mut_ptr()) } {
        1 => Some(surface),
        -1 => previous,
        _ => None,
    }
}

fn paint_perform(graphics: &mpc_sample_sdk::draw::Graphics, surface: [u8; 5]) {
    let effects = [
        ("Repeat", "Division", 0xfff18b76),
        ("Gate", "Division", 0xfff18b76),
        ("Slicer", "Division", 0xfff18b76),
        ("Reverse", "Slice", 0xfff18b76),
        ("Low Pass", "Cutoff", 0xffffcc61),
        ("High Pass", "Cutoff", 0xffffcc61),
        ("Drive", "Drive", 0xffffcc61),
        ("Crush", "Resolution", 0xffffcc61),
        ("Tape Stop", "Brake", 0xfff18b76),
        ("Dub Echo", "Delay", 0xff86cdd9),
        ("Ping Pong", "Delay", 0xff86cdd9),
        ("Flange", "Rate", 0xff86cdd9),
    ];
    let effect = usize::from(surface[0]);
    let (name, parameter, accent) =
        effects
            .get(effect)
            .copied()
            .unwrap_or(("Select FX", "Parameter", 0xffffcc61));
    let active = surface[1] == 1;
    let depth = usize::from(surface[2]);
    let position = usize::from(surface[3]);
    let unit = position as f64 / 127.0;
    let step = position / 32;
    let value = match effect {
        0..=3 => ["1/32", "1/16", "1/8", "1/4"][step].to_owned(),
        4 => format!("{:.0} Hz", 80.0 * 225.0_f64.powf(unit)),
        5 => format!("{:.0} Hz", 25.0 * 240.0_f64.powf(unit)),
        6 => format!("+{:.0} dB", 1.0 + 17.0 * unit),
        7 if (4..=16).contains(&surface[4]) => format!("{} bit", surface[4]),
        7 => format!("{} bit", 4 + position * 12 / 128),
        8 => format!("{:.0} ms", 90.0 + 810.0 * unit),
        9 | 10 => ["1/16", "1/8", "1/8D", "1/4"][step].to_owned(),
        11 => format!("{:.2} Hz", 0.12 * 25.0_f64.powf(unit)),
        _ => "-".to_owned(),
    };
    // The paint callback owns the app's Graphics object until it returns.
    unsafe {
        graphics.colour(0xff101318);
        graphics.rect(0, 0, 320, 240);
        graphics.colour(accent);
        graphics.rect(0, 0, 320, 3);
        graphics.text("MPC MIX   /   PERFORM", 15, 11, 175, 26, 13.0);
        graphics.colour(if active { 0xff233a30 } else { 0xff232831 });
        graphics.rect(247, 12, 57, 23);
        graphics.colour(if active { 0xff8bf2ad } else { 0xff9ca6b7 });
        graphics.text(if active { "ON" } else { "OFF" }, 247, 12, 57, 23, 13.0);
        graphics.colour(0xfff5f2e9);
        graphics.text(name, 15, 45, 290, 49, 37.0);
        for index in 0..effects.len() {
            graphics.colour(if index == effect { accent } else { 0xff303641 });
            graphics.rect(55 + 18 * index as i32, 99, 12, 3);
        }
        for (x, label, value, level) in [
            (
                15,
                "K2   Depth",
                format!("{}%", (depth * 100 + 63) / 127),
                depth,
            ),
            (167, parameter, value, position),
        ] {
            graphics.colour(0xff1a1f27);
            graphics.rect(x, 120, 138, 80);
            graphics.colour(0xffabb3bf);
            graphics.text(label, x + 5, 125, 128, 24, 13.0);
            graphics.colour(0xfff5f2e9);
            graphics.text(&value, x + 5, 148, 128, 27, 21.0);
            graphics.colour(0xff303641);
            graphics.rect(x + 10, 182, 118, 5);
            graphics.colour(accent);
            graphics.rect(x + 10, 182, (118 * level / 127) as i32, 5);
        }
        graphics.colour(0xffabb3bf);
        graphics.text(
            "DATA   Select / Toggle     K1   On/Off",
            14,
            207,
            292,
            22,
            12.0,
        );
    }
}

impl Mod for Chop {
    #[cfg(feature = "am-mod")]
    fn on_host_reset(&mut self) {
        self.ids = Default::default();
        self.generation = self.generation.wrapping_add(1);
        self.mixer_ids.clear();
        self.bank_names.clear();
        self.inventory_scan = None;
        self.next_scan = None;
        self.capture = None;
        self.detail = None;
        self.focus = None;
        self.hit = None;
        self.ui_page = None;
        if let Some(disk) = self.disk.take() {
            disk.cancel
                .store(true, std::sync::atomic::Ordering::Release);
        }
        for pad in &mut self.samples {
            pad.sample = None;
        }
        self.method_check = None;
        self.completion = None;
        self.amp_retry = None;
        self.button = None;
    }
    fn on_start(&mut self) {
        crate::pad_audio::install();
        #[cfg(feature = "am-mod")]
        if !crate::pad_audio::ready() {
            return;
        }
        #[cfg(feature = "firmware-1-4")]
        if crate::pad_audio::ready() {
            crate::sequence_clock::install();
        }
        let source = if cfg!(feature = "sd-fx-pilot") {
            if crate::pad_audio::ready() {
                "sd-fx-pilot"
            } else {
                "device-unverified"
            }
        } else if std::env::var("MPC_CHOP_EMULATOR").as_deref() == Ok("1") {
            "emulator"
        } else {
            "device-unverified"
        };
        let store = Store::new(source);
        if let Ok(mut state) = store.lock() {
            state.enable_controls(crate::pad_audio::ready());
            state.enable_writes(
                cfg!(feature = "sd-chop-editor")
                    || std::env::var("MPC_CHOP_WRITES").as_deref() == Ok("1"),
            );
        }
        self.store = Some(store.clone());
        self.samples = (0..crate::PAD_COUNT as u8)
            .map(|index| Pad {
                index,
                sample: None,
            })
            .collect();
        #[cfg(feature = "am-mod")]
        crate::am_mod::start_server(store.clone());
        #[cfg(not(feature = "am-mod"))]
        // Never block app startup waiting for USB, and never fall back to 0.0.0.0.
        std::thread::spawn(move || {
            loop {
                match crate::server::serve(
                    store.clone(),
                    "192.168.155.1:8787".parse().expect("static USB socket"),
                ) {
                    Ok(()) => return,
                    Err(error) if error.kind() == std::io::ErrorKind::AddrNotAvailable => {
                        std::thread::sleep(Duration::from_secs(1))
                    }
                    Err(error) => {
                        eprintln!("Chop bridge disabled: {error}");
                        return;
                    }
                }
            }
        });
    }

    fn on_pad(&mut self, _: mpc_sample_sdk::PadEvent) -> mpc_sample_sdk::Flow {
        self.next_scan = None;
        mpc_sample_sdk::Flow::Forward
    }
    fn on_button(&mut self, event: mpc_sample_sdk::ButtonEvent) -> mpc_sample_sdk::Flow {
        self.next_scan = None;
        self.button = self.ui_page.and_then(|page| {
            // Capture bytes only. The panel dispatch thread never calls a UI method.
            (event.surface != 0
                && !event.shift
                && !event.erase
                && mpc_sample_sdk::draw::painted() == page
                && mpc_sample_sdk::platform::page::is_sample_page(page))
            .then_some(event.bytes)
        });
        mpc_sample_sdk::Flow::Forward
    }

    fn on_cc(&mut self, event: mpc_sample_sdk::event::CcEvent) -> mpc_sample_sdk::Flow {
        if event.control == u32::from(mpc_sample_sdk::event::cc::MASTER) {
            crate::pad_audio::master(event.value);
        }
        mpc_sample_sdk::Flow::Forward
    }
    fn input(&self) -> mpc_sample_sdk::InputHooks {
        mpc_sample_sdk::InputHooks {
            surface: Some(|event| {
                if event.is_pad_press() && (0..16).contains(&event.code) {
                    use std::sync::atomic::Ordering::Relaxed;
                    let _ = PAD_HIT.try_update(Relaxed, Relaxed, |old| {
                        Some(((old >> 8) + 1) << 8 | event.code as u64)
                    });
                }
                if event.kind == 0xb0 && u16::from(event.note) == mpc_sample_sdk::event::cc::MASTER
                {
                    crate::pad_audio::master(u32::from(event.velocity));
                }
                mpc_sample_sdk::Flow::Forward
            }),
            ..Default::default()
        }
    }

    fn audio(&self) -> mpc_sample_sdk::AudioHooks {
        mpc_sample_sdk::AudioHooks {
            output: Some(crate::pad_audio::output),
            ..Default::default()
        }
    }

    fn on_paint(&mut self, graphics: &mut mpc_sample_sdk::draw::Graphics, event: PaintEvent) {
        if !event.sample_page {
            self.perform_screen = None;
            if self.ui_page.take().is_some() {
                self.next_scan = None;
                self.inventory_scan = None;
            }
            self.button = None;
            #[cfg(feature = "firmware-1-4")]
            if mpc_sample_sdk::platform::page::is_file_select(event.component) {
                self.read_browser_pads(event.component);
            }
            return;
        }
        let page = Some(event.component);
        if self.ui_page != page {
            self.button = None;
            self.ui_page = page;
        }
        request_page_paint(event.component);
        let perform = read_perform(self.perform_screen);
        if perform != self.perform_screen {
            self.perform_screen = perform;
            // The regular 1x1 heartbeat does not invalidate the current view.
            unsafe { mpc_sample_sdk::draw::repaint_component(event.component) };
        }
        if let Some(perform) = perform {
            paint_perform(graphics, perform);
        }
        let now = std::time::Instant::now();
        #[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
        if event.chop_mode
            && self
                .flatten_check
                .as_ref()
                .is_some_and(|job| now < job.deadline)
            && press_sample_button(event.component, false)
        {
            // Native Extract can leave the Sample page in Chop. Restore Trim
            // before publishing the replacement or applying its loop points.
            self.next_scan = None;
            return;
        }
        if self.capture.is_none()
            && self.detail.is_none()
            && self.completion.is_none()
            && self.next_scan.is_some_and(|next| now < next)
        {
            return;
        }
        self.next_scan = Some(now + Duration::from_millis(90));
        // SAFETY: the SDK just received this live Sample page from its owning UI paint.
        let selected = unsafe { selection::current(event.component) };
        let state = selection::page_state(event.component);
        let program = state.and_then(selection::program);
        let Some((program, start, end)) = program.and_then(program_table) else {
            self.capture = None;
            self.inventory_scan = None;
            for pad in 16..16 + self.mixer_ids.len() {
                crate::pad_audio::identify(pad, 0, 0);
                self.samples[pad].sample = None;
            }
            self.mixer_ids.clear();
            self.bank_names.clear();
            if let Some(mut store) = self.store.as_ref().and_then(|s| s.try_lock().ok()) {
                store.instrument_inventory(None, vec![], vec![]);
                store.publish(
                    vec![],
                    None,
                    "Waiting for current pad bank",
                    event.chop_mode,
                );
            }
            return;
        };
        let index = state
            .and_then(|s| pads::pad_for_state(program, s))
            .and_then(|n| u8::try_from(n).ok());
        let count = self.refresh_pads(program, start, end, index, now, false);
        self.wave_window(program, index);
        let (Some(selected), Some(index)) = (selected, index.filter(|n| usize::from(*n) < count))
        else {
            self.capture = None;
            self.focus = None;
            self.hit = None;
            if let Some(mut store) = self.store.as_ref().and_then(|s| s.try_lock().ok()) {
                store.chop_focus(
                    None,
                    None,
                    None,
                    PAD_HIT.load(std::sync::atomic::Ordering::Relaxed) >> 8,
                    None,
                );
                store.publish(
                    self.samples.clone(),
                    None,
                    "Pad inventory ready",
                    event.chop_mode,
                );
            }
            return;
        };
        let identity = (
            selected.sample(),
            sample::memory(selected.sample()).map_or(0, |memory| memory.buffer),
            selected.frames(),
            selected.channels(),
            selected.rate(),
        );
        // A table mismatch is an unsupported selection, never a reason to read another sample.
        let pad = usize::from(index);
        let known = if pad < self.ids.len() {
            self.ids[pad]
        } else {
            let (_, _, object, buffer, frames, channels, rate) = self.mixer_ids[pad - 16].0;
            (object, buffer, frames, channels, rate)
        };
        if known != identity {
            return;
        }
        let Some(current) = &mut self.samples[usize::from(index)].sample else {
            return;
        };
        #[cfg(feature = "sd-chop-editor")]
        {
            current.amp_env = crate::amp_env::stock::read(event.component);
        }
        #[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
        {
            current.sample_points = sample_points(selected);
        }
        current.slices = read_slices(selected.sample(), selected.frames()).unwrap_or_default();
        let stamp = PAD_HIT.load(std::sync::atomic::Ordering::Relaxed);
        let focus = event.chop_mode.then(|| (index, current.id.clone()));
        if self.focus != focus || focus.is_none() {
            self.hit = None;
        } else if stamp != self.seen && ((stamp & 255) as usize) < current.slices.len() {
            self.hit = Some((stamp & 255) as u8);
        }
        self.focus = focus;
        self.seen = stamp;
        if let Some(mut store) = self.store.as_ref().and_then(|s| s.try_lock().ok()) {
            store.chop_focus(
                event.chop_mode.then(|| slice::chop_kind(event.component)),
                event
                    .chop_mode
                    .then(|| selected_slice(event.component, current.slices.len()))
                    .flatten(),
                self.hit,
                stamp >> 8,
                if event.chop_mode {
                    stock_view(event.component, selected.frames())
                } else {
                    None
                },
            );
        }
        self.publish(index, event.chop_mode);
        #[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
        self.sample_editor(selected, index, event);
        #[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
        if self.native_flatten(selected, index, event) {
            return;
        }

        let target = self
            .store
            .as_ref()
            .and_then(|s| s.try_lock().ok())
            .and_then(|mut s| {
                let (until, target, desired) = s.chop_request.take()?;
                (until > std::time::Instant::now()
                    && target.matches(&s.read())
                    && self.samples[usize::from(index)]
                        .sample
                        .as_ref()
                        .is_some_and(|sample| target.matches_pad(index, sample)))
                .then_some(desired)
            });
        if target.is_some_and(|desired| desired != event.chop_mode)
            && !mpc_sample_sdk::event::shift()
            && !mpc_sample_sdk::event::erase()
        {
            // Resolve the control from this paint even on the first request after boot.
            let sent = if crate::pad_audio::ready() {
                press_sample_button(event.component, false)
            } else {
                self.button.as_ref().is_some_and(|button| unsafe {
                    mpc_sample_sdk::event::replay_button_live(
                        button,
                        mpc_sample_sdk::event::button::CHOP,
                    )
                })
            };
            if sent {
                unsafe {
                    mpc_sample_sdk::draw::repaint_component(event.component);
                }
                return;
            }
        }
        let zoom = |req: &MethodRequest, apply: bool| {
            let page = event.component;
            let anchor = if let Some(edge) = req.edge {
                let Some(sample) = &self.samples[index as usize].sample else {
                    return false;
                };
                let Some(i) = req.index else {
                    return false;
                };
                if selected_slice(page, sample.slices.len()) != Some(i) {
                    return false;
                }
                let range = &sample.slices[usize::from(i)];
                Some(match edge {
                    ZoomEdge::Start => range.start,
                    ZoomEdge::End => range.end,
                })
            } else {
                None
            };
            if apply {
                set_knob_zoom(page, selected.frames(), req, anchor)
            } else {
                zoom_matches(page, selected.frames(), req.span, anchor)
            }
        };
        if let Some((req, until, send)) = self.method_check.take() {
            let same = self.samples[index as usize]
                .sample
                .as_ref()
                .is_some_and(|s| req.target.matches_pad(index, s));
            if matches!(req.method.as_str(), "Open amp env" | "Close amp env") {
                let visible = self.samples[index as usize]
                    .sample
                    .as_ref()
                    .is_some_and(|s| s.amp_env.is_some());
                let active = same && event.chop_mode && until > std::time::Instant::now();
                if !active || visible == (req.method == "Open amp env") {
                    let _ = send.try_send(active);
                } else {
                    if let Some((left, next)) = self.amp_retry
                        && left > 0
                        && std::time::Instant::now() >= next
                    {
                        if !press_sample_button(event.component, true) {
                            let _ = send.try_send(false);
                            return;
                        }
                        self.amp_retry = Some((
                            left - 1,
                            std::time::Instant::now() + Duration::from_millis(100),
                        ));
                    }
                    self.method_check = Some((req, until, send));
                }
            } else if let Some(edit) = req.amp {
                let confirmed = self.samples[index as usize]
                    .sample
                    .as_ref()
                    .and_then(|s| s.amp_env)
                    .and_then(|env| edit.current(env))
                    == Some(edit.value);
                let active = same && event.chop_mode && until > std::time::Instant::now();
                if active && !confirmed {
                    self.method_check = Some((req, until, send));
                } else {
                    let _ = send.try_send(active && confirmed);
                }
            } else if let Some(wanted) = req.index.filter(|_| req.edge.is_none()) {
                let active = same && event.chop_mode && until > std::time::Instant::now();
                let confirmed = self
                    .store
                    .as_ref()
                    .and_then(|s| s.try_lock().ok())
                    .is_some_and(|s| {
                        let snap = s.read();
                        snap.selected_slice == Some(wanted) && req.target.matches(&snap)
                    });
                if active && !confirmed {
                    self.method_check = Some((req, until, send));
                } else {
                    let _ = send.try_send(active && confirmed);
                }
            } else if matches!(req.method.as_str(), "Fine knobs" | "Match zoom") {
                let active = same && event.chop_mode && until > std::time::Instant::now();
                if active && zoom(&req, false) {
                    let _ = send.try_send(true);
                } else if active {
                    if !self.zoom_retried {
                        self.zoom_retried = true;
                        zoom(&req, true);
                    }
                    self.method_check = Some((req, until, send));
                } else {
                    let _ = send.try_send(false);
                }
            } else {
                let expected = match req.method.as_str() {
                    "Manual" => 0,
                    "Threshold" => 1,
                    _ => 2,
                };
                let valid =
                    event.chop_mode && same && slice::chop_kind(event.component) == expected;
                let regions = match req.method.as_str() {
                    "Regions 4" => 4,
                    "Regions 8" => 8,
                    "Regions 16" => 16,
                    _ => 0,
                };
                if valid
                    && (regions == 0
                        || self.samples[index as usize]
                            .sample
                            .as_ref()
                            .is_some_and(|s| s.slices.len() == regions))
                {
                    let _ = send.try_send(true);
                } else if valid && until > std::time::Instant::now() {
                    self.method_check = Some((req, until, send));
                } else {
                    let _ = send.try_send(false);
                }
            }
        }
        if self.method_check.is_none()
            && let Some((req, until, send)) = self
                .store
                .as_ref()
                .and_then(|s| s.try_lock().ok())
                .and_then(|mut s| s.method_request.take())
        {
            let safe = self
                .store
                .as_ref()
                .and_then(|s| s.try_lock().ok())
                .is_some_and(|s| {
                    let snap = s.read();
                    snap.revision == req.revision
                        && req.target.matches(&snap)
                        && snap.marker_editing
                        && !snap.stale
                });
            if matches!(req.method.as_str(), "Open amp env" | "Close amp env") {
                if safe && event.chop_mode && unsafe { selected.is_current() } {
                    self.amp_retry = Some((3, std::time::Instant::now()));
                    self.method_check = Some((req, until, send));
                    unsafe {
                        mpc_sample_sdk::draw::repaint_component(event.component);
                    }
                } else {
                    let _ = send.try_send(false);
                }
            } else if let Some(edit) = req.amp {
                #[cfg(feature = "sd-chop-editor")]
                let applied = safe
                    && event.chop_mode
                    && until > std::time::Instant::now()
                    && unsafe { selected.is_current() }
                    && crate::amp_env::stock::read(event.component)
                        .and_then(|env| edit.current(env))
                        == Some(edit.expected)
                    && crate::amp_env::stock::apply(index, edit);
                #[cfg(not(feature = "sd-chop-editor"))]
                let applied = {
                    let _ = edit;
                    false
                };
                if applied {
                    self.method_check = Some((req, until, send));
                    unsafe {
                        mpc_sample_sdk::draw::repaint_component(event.component);
                    }
                } else {
                    let _ = send.try_send(false);
                }
            } else if let Some(wanted) = req.index.filter(|_| req.edge.is_none()) {
                let count = self.samples[index as usize]
                    .sample
                    .as_ref()
                    .map_or(0, |s| s.slices.len());
                if safe
                    && event.chop_mode
                    && until > std::time::Instant::now()
                    && unsafe { selected.is_current() }
                    && select_native_slice(event.component, count, wanted)
                {
                    self.method_check = Some((req, until, send));
                } else {
                    let _ = send.try_send(false);
                }
            } else if matches!(req.method.as_str(), "Fine knobs" | "Match zoom") {
                let ok = safe
                    && event.chop_mode
                    && until > std::time::Instant::now()
                    && unsafe { selected.is_current() }
                    && zoom(&req, true);
                self.zoom_retried = false;
                if ok {
                    self.method_check = Some((req, until, send));
                } else {
                    let _ = send.try_send(false);
                }
            } else {
                let ok = safe
                    && event.chop_mode
                    && until > std::time::Instant::now()
                    && unsafe { selected.is_current() }
                    && self.apply_method(selected, index, event, &req.method);
                if ok {
                    self.method_check = Some((req, until, send));
                } else {
                    let _ = send.try_send(false);
                }
            }
        }
        self.apply_pending(selected, index, event);
        if let Some(job) = &self.disk {
            let obsolete = self.samples[usize::from(index)]
                .sample
                .as_ref()
                .is_none_or(|s| s.id != job.id);
            if obsolete {
                job.cancel.store(true, std::sync::atomic::Ordering::Relaxed);
            }
            match job.result.try_recv() {
                Err(std::sync::mpsc::TryRecvError::Empty) => {}
                outcome => {
                    if let Some(sample) = &mut self.samples[job.pad].sample
                        && sample.id == job.id
                    {
                        if let Ok(Some(peaks)) = outcome {
                            sample.peaks = peaks;
                            sample.waveform_status = "ready · WAV".into();
                        } else if obsolete || job.cancel.load(std::sync::atomic::Ordering::Relaxed)
                        {
                            sample.waveform_status = "Select this pad on MPC".into();
                        } else {
                            sample.waveform_status = "Source WAV unavailable".into();
                        }
                    }
                    self.disk = None;
                }
            }
        }
        let Some(current) = &mut self.samples[usize::from(index)].sample else {
            return;
        };
        if current.peaks.is_empty()
            && self.disk.is_none()
            && current.waveform_status != "Source WAV unavailable"
            && self.capture.as_ref().is_none_or(|c| c.identity != identity)
        {
            self.capture = sample::memory(selected.sample()).and_then(|memory| {
                Peaks::new(selected.frames(), selected.channels()).map(|peaks| Capture {
                    identity,
                    memory,
                    peaks,
                })
            });
            current.waveform_status = "loading".into();
            if self.capture.is_none() {
                let frames = selected.frames();
                let channels = selected.channels();
                let rate = selected.rate();
                // Resolve the selected object's WAV on its owning thread; only a path crosses to the worker.
                if let Some(path) = paths::for_sample(selected.sample(), frames, channels, rate) {
                    if let Some(name) = path.file_stem().and_then(|s| s.to_str()) {
                        current.name = name.chars().take(120).collect();
                    }
                    let (send, result) = std::sync::mpsc::sync_channel(1);
                    let cancel = std::sync::Arc::new(std::sync::atomic::AtomicBool::new(false));
                    let flag = cancel.clone();
                    if std::thread::Builder::new()
                        .name("chop-waveform".into())
                        .spawn(move || {
                            let peaks =
                                crate::disk_wave::read(&path, frames, channels, rate, &flag);
                            let _ = send.send(peaks);
                        })
                        .is_ok()
                    {
                        self.disk = Some(DiskWave {
                            id: current.id.clone(),
                            pad: usize::from(index),
                            cancel,
                            result,
                        });
                    } else {
                        current.waveform_status = "Source WAV unavailable".into();
                    }
                } else {
                    current.waveform_status = "Source WAV unavailable".into();
                }
            }
        }
        if let Some(capture) = &mut self.capture {
            if capture.identity != identity {
                self.capture = None;
            } else {
                let total = selected.frames() as usize * usize::from(selected.channels());
                let at = capture.peaks.cells();
                let count = (total - at).min(8192);
                let mut bytes = [0_u8; 32768];
                let raw = &mut bytes[..count * 4];
                let address = capture.memory.buffer.checked_add(at * 4);
                let read = address.is_some_and(|address| image::read(address, raw));
                // SAFETY: still the same live page, on the UI thread, with no native mutation.
                if !read || !unsafe { selected.is_current() } {
                    self.capture = None;
                    current.peaks.clear();
                    current.waveform_status = "Selection changed during capture".into();
                } else {
                    let audio: Vec<_> = raw
                        .chunks_exact(4)
                        .map(|v| f32::from_le_bytes([v[0], v[1], v[2], v[3]]))
                        .collect();
                    if !capture.peaks.push(&audio) {
                        self.capture = None;
                        return;
                    }
                    if let Some(peaks) = capture.peaks.finish() {
                        current.peaks = peaks;
                        current.waveform_status = "ready".into();
                        self.capture = None;
                    } else {
                        // SAFETY: request another asynchronous paint of this live component.
                        unsafe {
                            mpc_sample_sdk::draw::repaint_component(event.component);
                        }
                    }
                }
            }
        }
        // UI callbacks never wait on HTTP serialization or a network client.
        self.publish(index, event.chop_mode);
    }
}

impl Chop {
    // K3 sets the region count on the same live binding as the SDK's chop kind.
    // The firmware's setter notifies the model and recalculates cuts on the UI thread.
    fn region_count(binding: usize, count: u32) -> bool {
        let base = image::base();
        if !matches!(count, 4 | 8 | 16)
            || image::read_u32(base + image::abi_offset(0x15d12c8, 0x1c542f8)) != Some(0x910c6280)
            || image::read_u32(base + image::abi_offset(0x15d1380, 0x1c543b0))
                != Some(image::abi_offset(0x97fd4fbc, 0x97df95b4) as u32)
        {
            return false;
        }
        let Some(flags) = image::read_u32(binding + 0x340) else {
            return false;
        };
        let Some(owner) = image::read_u64(binding + 0x338).map(|v| v as usize) else {
            return false;
        };
        if flags & 1 == 0 && owner != 0 {
            if image::read_pointer(binding + 0x328).unwrap_or(0) == 0 {
                return false;
            }
            let Some(invoke) = image::read_pointer(binding + 0x330).filter(|p| *p != 0) else {
                return false;
            };
            unsafe {
                image::void_of_three_pointers(
                    invoke,
                    binding + 0x318,
                    owner,
                    core::ptr::addr_of!(count) as usize,
                );
            }
        } else {
            unsafe {
                image::void_of_pointer_value(
                    base + image::abi_offset(0x1525270, 0x1439a80),
                    binding + 0x2d8,
                    count,
                );
            }
        }
        image::read_u32(binding + 0x2f4) == Some(count)
    }
    fn apply_method(
        &mut self,
        selected: selection::Selection,
        index: u8,
        event: PaintEvent,
        method: &str,
    ) -> bool {
        let screen = event.component;
        let old_kind = slice::chop_kind(screen);
        let Some(old) = slice::Snapshot::read(selected.sample()) else {
            return false;
        };
        let count = match method {
            "Regions 4" => 4,
            "Regions 8" => 8,
            "Regions 16" => 16,
            _ => 0,
        };
        let kind = if count > 0 {
            2
        } else if method == "Threshold" {
            1
        } else {
            0
        };
        // K3's binding owns the native algorithm, including Threshold's current setting.
        let Some(binding) =
            image::read_pointer(screen + image::abi_offset(0x168, 0x1a8)).filter(|p| *p != 0)
        else {
            return false;
        };
        let old_count = image::read_u32(binding + 0x2f4);
        if !(0..=2).contains(&old_kind) || count > 0 && !matches!(old_count, Some(4 | 8 | 16)) {
            return false;
        }
        let applied = (count == 0 || Self::region_count(binding, count as u32))
            && unsafe { slice::set_kind(screen, kind) }
            && slice::chop_kind(screen) == kind;
        let mut ranges = read_slices(selected.sample(), selected.frames()).unwrap_or_default();
        let ok = applied;
        if !ok {
            let restored = (count == 0
                || old_count.is_some_and(|n| Self::region_count(binding, n)))
                && unsafe {
                    slice::set_kind(screen, old_kind)
                        && old.restore(selected.sample(), selected.frames())
                };
            if !restored && let Some(mut s) = self.store.as_ref().and_then(|s| s.try_lock().ok()) {
                s.enable_writes(false);
            }
            ranges = read_slices(selected.sample(), selected.frames()).unwrap_or_default();
        }
        if let Some(v) = self.samples[index as usize].sample.as_mut() {
            v.slices = ranges;
        }
        self.publish(index, true);
        ok
    }
    #[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
    fn native_flatten(
        &mut self,
        selected: selection::Selection,
        index: u8,
        event: PaintEvent,
    ) -> bool {
        use mpc_sample_sdk::platform::extract::{Generated, Source, run};
        let Some(shared) = self.store.as_ref() else {
            return false;
        };
        let Ok(mut store) = shared.try_lock() else {
            return false;
        };
        let state = store.read();
        if let Some(job) = self.flatten_check.take() {
            if let Some(sample) = state.sample(index).filter(|sample| {
                !state.chop_mode
                    && index == job.target.pad
                    && state.session_id == job.target.session_id
                    && sample.id != job.target.sample_id
                    && usize::try_from(sample.frames).ok() == Some(job.pcm.len() / 2)
            }) {
                let _ = job.reply.send(Ok(sample.id.clone()));
                store.native_flatten_busy = false;
            } else if std::time::Instant::now() >= job.deadline {
                let _ = job
                    .reply
                    .send(Err("MPC did not confirm replacement".into()));
                store.native_flatten_busy = false;
            } else {
                self.flatten_check = Some(job);
            }
            return false;
        }
        let Some(job) = store.native_flatten.take() else {
            return false;
        };
        if std::time::Instant::now() >= job.deadline
            || !crate::native_flatten::accepts(&job.target, &state)
            || !unsafe { selected.is_current() }
            || mpc_sample_sdk::event::shift()
            || mpc_sample_sdk::event::erase()
        {
            let _ = job
                .reply
                .send(Err("Source or destination pad changed".into()));
            store.native_flatten_busy = false;
            return false;
        }
        drop(store);
        let timestamp = std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)
            .unwrap_or_default()
            .as_millis();
        let bank = char::from(b'A' + index / 16);
        // Stock Save resolves files by sample name. Avoid its duplicate-name suffix.
        let name =
            std::ffi::CString::new(format!("Flat {bank}{:02} {timestamp:x}", index % 16 + 1))
                .expect("Flatten names are ASCII without NUL");
        let result = unsafe {
            run(Source::Generated(Generated {
                screen: event.component,
                name: &name,
                audio: &job.pcm,
                channels: 2,
                destination: i32::from(index),
            }))
        };
        match result {
            Ok(_) => {
                self.flatten_check = Some(job);
                self.inventory_scan = None;
                self.next_scan = None;
                request_page_paint(event.component);
                true
            }
            Err(error) => {
                let _ = job.reply.send(Err(error.to_string()));
                shared
                    .lock()
                    .unwrap_or_else(std::sync::PoisonError::into_inner)
                    .native_flatten_busy = false;
                false
            }
        }
    }

    #[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
    fn sample_editor(&mut self, selected: selection::Selection, index: u8, event: PaintEvent) {
        use crate::smpl::{Edit, Handle};
        use mpc_sample_sdk::platform::control;
        let Some(shared) = self.store.as_ref() else {
            return;
        };
        if let Some((job, before)) = self.sample_check.take() {
            let Ok(store) = shared.try_lock() else {
                self.sample_check = Some((job, before));
                return;
            };
            let state = store.read();
            drop(store);
            let confirmed = match job.request.edit {
                Edit::Extract { ref range, .. } if job.request.target.matches(&state) => {
                    let source = state.sample(index);
                    let mut destinations = before
                        .iter()
                        .zip(&state.empty_slots)
                        .enumerate()
                        .filter(|(_, (old, new))| **old == Some(true) && **new == Some(false))
                        .filter_map(|(i, _)| {
                            let pad = u8::try_from(i).ok()?;
                            let assigned = state.sample(pad)?;
                            (assigned.frames.abs_diff(range.end - range.start) <= 1
                                && source.is_some_and(|s| {
                                    s.channels == assigned.channels
                                        && s.sample_rate == assigned.sample_rate
                                }))
                            .then_some(pad)
                        });
                    destinations
                        .next()
                        .filter(|_| destinations.next().is_none())
                        .map(Some)
                }
                _ if !job.request.target.matches(&state) => {
                    let _ = job.reply.send(Err("sample_changed"));
                    return;
                }
                _ => sample_points(selected).and_then(|p| match job.request.edit {
                    Edit::Move { handle, frame, .. } => match handle {
                        Handle::Start => p.start == frame,
                        Handle::End => p.end == frame,
                        Handle::LoopStart => p.loop_start == frame,
                    }
                    .then_some(None),
                    Edit::Loop { enabled, .. } => (p.looping == enabled).then_some(None),
                    _ => None,
                }),
            };
            if let Some(destination) = confirmed {
                let _ = job.reply.send(Ok(destination));
            } else if std::time::Instant::now() >= job.deadline {
                let _ = job.reply.send(Err("edit_not_confirmed"));
            } else {
                self.sample_check = Some((job, before));
            }
            return;
        }
        let Some((job, state)) = shared
            .try_lock()
            .ok()
            .and_then(|mut store| Some((store.smpl_job.take()?, store.read())))
        else {
            return;
        };
        if std::time::Instant::now() >= job.deadline
            || !job.request.accepts(&state)
            || !unsafe { selected.is_current() }
            || mpc_sample_sdk::event::shift()
            || mpc_sample_sdk::event::erase()
        {
            let _ = job.reply.send(Err("sample_changed"));
            return;
        }
        let before = state.empty_slots;
        let applied = match job.request.edit {
            Edit::Extract { .. } => {
                self.inventory_scan = None;
                sample_button(event.component, true, true)
            }
            Edit::Move { handle, frame, .. } => {
                if u64::from(frame) != frame as f32 as u64 {
                    let _ = job.reply.send(Err("frame_precision"));
                    return;
                }
                sample_control(event.component, selected, index).is_some_and(
                    |(context, program)| {
                        let op = match handle {
                            Handle::Start => control::TRIM_START,
                            Handle::End => control::TRIM_END,
                            Handle::LoopStart => 0x46a,
                        };
                        unsafe {
                            if matches!(handle, Handle::Start | Handle::LoopStart) {
                                // These are independent handles; release the stock Loop Lock before moving either.
                                let _ =
                                    control::apply(context, program, i32::from(index), 0x3fe, 0.);
                            }
                            let _ = control::apply(
                                context,
                                program,
                                i32::from(index),
                                op,
                                frame as f32,
                            );
                        }
                        true
                    },
                )
            }
            Edit::Loop { enabled, .. } => sample_control(event.component, selected, index)
                .is_some_and(|(context, program)| {
                    unsafe {
                        let _ = control::apply(
                            context,
                            program,
                            i32::from(index),
                            0xd28,
                            if enabled { 1. / 3. } else { 0. },
                        );
                    }
                    true
                }),
        };
        if applied {
            self.sample_check = Some((job, before));
            self.next_scan = None;
            request_page_paint(event.component);
        } else {
            let _ = job.reply.send(Err("sample_control_unavailable"));
        }
    }

    fn wave_window(&mut self, program: usize, selected: Option<u8>) {
        if self
            .detail_worker
            .as_ref()
            .is_some_and(|w| !w.is_finished())
        {
            return;
        }
        let resolve = |r: &crate::wave::Request| {
            if (!r.pcm && selected != Some(r.pad)) || r.deadline < std::time::Instant::now() {
                return None;
            }
            let pad = usize::from(r.pad);
            let source = self.samples.get(pad)?.sample.as_ref()?;
            if r.sample != source.id || r.end > source.frames {
                return None;
            }
            let object = pads::sample_for_pad(program, i32::from(r.pad))?;
            let (frames, channels, rate) = sample::geometry(object)?;
            let memory = sample::memory(object);
            let buffer = memory.as_ref().map_or(0, |m| m.buffer);
            let identity = if pad < self.ids.len() {
                self.ids[pad]
            } else {
                let (owner, _, object, buffer, frames, channels, rate) =
                    self.mixer_ids.get(pad - 16)?.0;
                if owner != program {
                    return None;
                }
                (object, buffer, frames, channels, rate)
            };
            (identity == (object, buffer, frames, channels, rate))
                .then_some((object, frames, channels, rate, memory))
        };
        // Keep an active PCM chunk intact while viewports and other pads queue.
        let incoming =
            self.detail
                .is_none()
                .then(|| {
                    self.store.as_ref()?.try_lock().ok().and_then(|mut s| {
                        s.wave_request.take().or_else(|| s.pcm_requests.pop_front())
                    })
                })
                .flatten();
        if let Some(r) = incoming {
            let Some((object, frames, channels, rate, memory)) = resolve(&r) else {
                let _ = r.send.try_send(Err("sample_changed"));
                return;
            };
            if memory.is_some() {
                let data = crate::wave::Detail::for_request(&r, channels);
                self.detail = Some((r, data, 0));
            } else if let Some(path) = paths::for_sample(object, frames, channels, rate) {
                self.detail_worker = std::thread::Builder::new()
                    .name("wave-window".into())
                    .spawn(move || crate::disk_wave::window(&path, frames, channels, rate, r))
                    .ok();
            } else {
                let _ = r.send.try_send(Err("wav_unavailable"));
            }
        }
        let Some((r, data, at)) = &mut self.detail else {
            return;
        };
        let Some((_, _, channels, _, Some(memory))) = resolve(r) else {
            if let Some((r, _, _)) = self.detail.take() {
                let _ = r.send.try_send(Err("sample_changed"));
            }
            return;
        };
        let channels = usize::from(channels);
        let n = ((r.end - r.start - *at) as usize).min(8192 / channels);
        let address = memory
            .buffer
            .checked_add((r.start + *at) as usize * channels * 4);
        let mut bytes = [0u8; 32768];
        let raw = &mut bytes[..n * channels * 4];
        if !address.is_some_and(|a| image::read(a, raw)) || resolve(r).is_none() {
            self.detail = None;
            return;
        }
        data.push(
            *at,
            raw.chunks_exact(4)
                .map(|v| f32::from_le_bytes([v[0], v[1], v[2], v[3]])),
        );
        *at += n as u32;
        if *at == r.end - r.start
            && let Some((r, data, _)) = self.detail.take()
        {
            let _ = r.send.try_send(Ok(data));
        }
    }
    fn publish(&self, index: u8, chop_mode: bool) {
        if let Some(store) = &self.store {
            if let Ok(mut store) = store.try_lock() {
                let read_only = store.read().read_only;
                store.publish(
                    self.samples.clone(),
                    Some(index),
                    if read_only {
                        "Read-only · trim readback/save not verified"
                    } else {
                        "Native marker editing enabled"
                    },
                    chop_mode,
                );
            }
        }
    }

    fn apply_pending(&mut self, selected: selection::Selection, index: u8, event: PaintEvent) {
        let Some(shared) = self.store.as_ref().cloned() else {
            return;
        };
        if !self.flush_completion() {
            unsafe {
                mpc_sample_sdk::draw::repaint_component(event.component);
            }
            return;
        }
        let pending = shared
            .try_lock()
            .ok()
            .and_then(|mut store| store.writer.take());
        let Some(request) = pending else {
            return;
        };
        let gate = shared
            .try_lock()
            .map_err(|_| "writer_busy")
            .and_then(|store| crate::write::validate(&request, &store.read()));
        if let Err(error) = gate {
            self.completion = Some(Completion {
                id: request.request_id,
                outcome: Err(error),
                path: None,
            });
            self.flush_completion();
            return;
        }
        // SAFETY: this selection was read and checked in this live page's UI paint.
        let live = unsafe { selected.is_current() }
            && event.chop_mode
            && (cfg!(feature = "sd-chop-editor") || sample::memory(selected.sample()).is_some())
            && request.pad == index
            && self.samples[usize::from(index)]
                .sample
                .as_ref()
                .is_some_and(|s| {
                    s.id == request.sample_id
                        && s.frames == request.frames
                        && s.slices == request.expected_slices
                });
        let keep_slice = self.samples[index as usize]
            .sample
            .as_ref()
            .and_then(|s| selected_slice(event.component, s.slices.len()));
        let previous = slice::Snapshot::read(selected.sample());
        let kind = slice::chop_kind(event.component);
        let mut result = Err("native_sample_unavailable");
        let mut path = None;
        if live && kind >= 0 {
            if let Some(previous) = previous {
                // SAFETY: the live Sample page and selected sample are exclusively accessed on their UI thread.
                let applied = unsafe {
                    slice::set_manual(event.component)
                        && slice::write_markers(
                            selected.sample(),
                            &request.positions,
                            request.edit_end(),
                            event.component,
                        )
                        && selected.is_current()
                };
                if applied {
                    path = paths::from_object(selected.sample(), selected.frames());
                    if let Some(sample) = &mut self.samples[usize::from(index)].sample {
                        sample.slices =
                            read_slices(selected.sample(), selected.frames()).unwrap_or_default();
                    }
                    self.publish(index, true);
                    result = Ok(());
                } else {
                    // SAFETY: restore the native mode before restoring exact custom slice ends, on the same UI thread.
                    let restored = unsafe {
                        slice::set_kind(event.component, kind)
                            && previous.restore(selected.sample(), selected.frames())
                    };
                    result = Err(if restored {
                        "native_write_failed_rolled_back"
                    } else {
                        "rollback_failed"
                    });
                }
                // SDK marker replacement selects the first slice. Keep the editing cursor
                // when a boundary moves or clamp it to the surviving range after a merge.
                if let (Some(i), Some(count)) = (
                    keep_slice,
                    slice::slice_count(selected.sample()).map(|s| s.count as usize),
                ) {
                    if count > 0 && unsafe { selected.is_current() } {
                        select_native_slice(event.component, count, i.min((count - 1) as u8));
                    }
                }
                // SAFETY: request native redraw while its owning page is still live in this callback.
                unsafe {
                    mpc_sample_sdk::draw::repaint_component(event.component);
                }
            }
        }
        self.completion = Some(Completion {
            id: request.request_id,
            outcome: result,
            path,
        });
        self.flush_completion();
    }

    fn flush_completion(&mut self) -> bool {
        let Some(completion) = &self.completion else {
            return true;
        };
        let Some(shared) = &self.store else {
            return false;
        };
        let Ok(mut store) = shared.try_lock() else {
            return false;
        };
        if completion.outcome == Err("rollback_failed") {
            store.enable_writes(false);
        }
        // A network reader must never turn an applied edit into a lost acknowledgement.
        let state = store.read();
        store.publish(
            self.samples.clone(),
            state.selected_pad,
            "Native marker readback verified",
            state.chop_mode,
        );
        let revision = store.read().revision;
        store
            .writer
            .track_file(&completion.id, completion.path.clone());
        store
            .writer
            .finish(&completion.id, completion.outcome.map(|()| revision));
        self.completion = None;
        true
    }
}

// 1.3.0.12 SampleScreen binds AC50ControlSurface at +0x108. The UI implementation
// derives from that surface at offset zero. Use its CHOP observable on the UI thread.
#[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
fn sample_control(page: usize, selected: selection::Selection, pad: u8) -> Option<(usize, usize)> {
    mpc_sample_sdk::platform::control::sample_page_binding(page, selected.state(), pad)
}

#[cfg(all(feature = "sd-chop-editor", feature = "firmware-1-4"))]
fn sample_points(selected: selection::Selection) -> Option<crate::smpl::Points> {
    // 1.4.0.8 selected layer's stock sliceInfo.Start/End/LoopStart and layer loopMode.
    // Stock Save Project writes the same inclusive coordinates to the XPJ.
    let layer = image::read_pointer(selected.state() + 0x23a8)?;
    if image::read_pointer(layer + 0x4a8)? != selected.sample() {
        return None;
    }
    let mode = image::read_u32(layer + 0x898)?;
    if mode > 3 {
        return None;
    }
    let raw_end = image::read_u32(layer + 0x970)?;
    // A stock Extract can store the frame count as its full-length end.
    let end = if raw_end == selected.frames() {
        raw_end.checked_sub(1)?
    } else {
        raw_end
    };
    let points = crate::smpl::Points {
        start: image::read_u32(layer + 0x918)?,
        end,
        loop_start: image::read_u32(layer + 0x9c8)?,
        looping: mode != 0,
    };
    points.valid(selected.frames()).then_some(points)
}

fn press_sample_button(page: usize, b1: bool) -> bool {
    sample_button(page, b1, false)
}

fn sample_button(page: usize, b1: bool, shifted: bool) -> bool {
    if mpc_sample_sdk::event::shift() || mpc_sample_sdk::event::erase() {
        return false;
    }
    const SET_BUTTON: usize = image::abi_offset(0x13904f0, 0x1425600);
    if !crate::pad_audio::ready() || !mpc_sample_sdk::platform::page::is_sample_page(page) {
        return false;
    }
    let base = image::base();
    let Some(surface) = image::read_pointer(page + image::abi_offset(0x108, 0x148)) else {
        return false;
    };
    if image::read_pointer(surface) != Some(base + image::abi_offset(0x6d8bcd8, 0x7622528))
        || image::read_u32(base + SET_BUTTON) != Some(0xd503233f)
        || image::read_u32(base + image::abi_offset(0x159f388, 0x1c344b8)) != Some(0xd284a20e)
        || image::read_u32(base + image::abi_offset(0x159f48c, 0x1c345bc)) != Some(0xd2837908)
    {
        return false;
    }
    let property = surface + if b1 { 0x1bc8 } else { 0x2510 };
    let mut held = [0xff];
    if !image::read(property + 0x50, &mut held) || held != [0] {
        return false;
    }
    let shift = surface + 0x2250;
    if shifted && (!image::read(shift + 0x50, &mut held) || held != [0]) {
        return false;
    }
    // A shifted B1 on the stock Chop page extracts the currently selected slice.
    unsafe {
        if shifted {
            image::void_of_pointer_value(base + SET_BUTTON, shift, 1);
        }
        image::void_of_pointer_value(base + SET_BUTTON, property, 1);
        image::void_of_pointer_value(base + SET_BUTTON, property, 0);
        if shifted {
            image::void_of_pointer_value(base + SET_BUTTON, shift, 0);
        }
    }
    true
}

// The SDK's slice::write_markers uses this observable and its stock selection setter.
fn slice_property(page: usize) -> Option<usize> {
    let owner = image::read_pointer(page.checked_add(image::abi_offset(0x180, 0x1c0))?)?;
    (owner != 0).then(|| owner.checked_add(0x618)).flatten()
}
fn selected_slice(page: usize, count: usize) -> Option<u8> {
    let index = u8::try_from(image::read_u32(slice_property(page)?.checked_add(0x34)?)?).ok()?;
    (usize::from(index) < count).then_some(index)
}
fn select_native_slice(page: usize, count: usize, index: u8) -> bool {
    let Some(property) = slice_property(page) else {
        return false;
    };
    let setter = image::base() + image::abi_offset(0x16680a0, 0x1cddf70);
    if usize::from(index) >= count
        || selected_slice(page, count).is_none()
        || image::read_u32(setter) != Some(0xd503233f)
    {
        return false;
    }
    let mut value = i32::from(index);
    unsafe {
        image::void_of_two_pointers(setter, property, (&mut value as *mut i32) as usize);
        mpc_sample_sdk::draw::repaint_component(page);
    }
    true
}

// The Sample screen's waveform exposes its visible fraction and left edge.
fn stock_view(page: usize, frames: u32) -> Option<Slice> {
    if frames == 0 || !mpc_sample_sdk::platform::page::is_sample_page(page) {
        return None;
    }
    let waveform = if cfg!(feature = "firmware-1-4") {
        let viewport = page + 0x2720;
        if image::read_pointer(viewport)? != image::base() + 0x76fa060 {
            return None;
        }
        let waveform = image::read_pointer(viewport + 0x128)?;
        if image::read_pointer(waveform)? != image::base() + 0x76e4130 {
            return None;
        }
        waveform
    } else {
        page + 0x24a8
    };
    let fraction = f32::from_bits(image::read_u32(waveform + 0x204)?) as f64;
    let left = f32::from_bits(image::read_u32(waveform + 0x26c)?) as f64;
    if !fraction.is_finite()
        || !left.is_finite()
        || !(0.0..=1.001).contains(&fraction)
        || fraction <= 0.
    {
        return None;
    }
    let span = (fraction * frames as f64).round().clamp(1., frames as f64) as u32;
    let start = (left * frames as f64)
        .round()
        .clamp(0., (frames - span) as f64) as u32;
    Some(Slice {
        start,
        end: start + span,
    })
}
// Use the physical panel's Shift + zoom path only while its two named zoom
// controls are actually showing. This never issues a slice or trim write.
fn zoom_matches(page: usize, frames: u32, span: Option<u32>, anchor: Option<u32>) -> bool {
    let wanted = span.unwrap_or(200).max(200).min(frames);
    stock_view(page, frames).is_some_and(|v| {
        let width = v.end - v.start;
        width.abs_diff(wanted) <= 2 + (wanted as f64 * 0.055) as u32
            && anchor.is_none_or(|frame| {
                let left = frame.saturating_sub(width / 2).min(frames - width);
                v.start.abs_diff(left) <= 2 + width / 30
            })
    })
}
fn set_knob_zoom(page: usize, frames: u32, req: &MethodRequest, anchor: Option<u32>) -> bool {
    let span = req.span;
    // The stock zoom is logarithmic, from the full sample to a 200-frame window.
    let fraction = match span {
        None => 1.,
        Some(_) if frames <= 200 => 0.,
        Some(n) => {
            (f64::from(n.clamp(200, frames)) / f64::from(frames)).ln()
                / (200.0 / f64::from(frames)).ln()
        }
    };
    let target = ((fraction * 100.).round() / 100.) as f32;
    let at_target = || {
        if cfg!(feature = "firmware-1-4") {
            return zoom_matches(page, frames, span, None);
        }
        [0x30bc, 0x375c].iter().all(|off| {
            image::read_u32(page + off).is_some_and(|u| (f32::from_bits(u) - target).abs() < 0.011)
        })
    };
    let base = image::base();
    let Some(surface) = image::read_pointer(page + image::abi_offset(0x108, 0x148)) else {
        return false;
    };
    if !crate::pad_audio::ready()
        || !mpc_sample_sdk::platform::page::is_sample_page(page)
        || stock_view(page, frames).is_none()
        || image::read_pointer(surface) != Some(base + image::abi_offset(0x6d8bcd8, 0x7622528))
        || image::read_u32(base + image::abi_offset(0x159f400, 0x1c34530)) != Some(0xd2844a12)
        || image::read_u32(base + image::abi_offset(0x159f274, 0x1c343a4))
            != Some(image::abi_offset(0x17f871af, 0x17e0a13f) as u32)
        || image::read_u32(base + image::abi_offset(0x159f2d4, 0x1c34404))
            != Some(image::abi_offset(0x17f87197, 0x17e0a127) as u32)
        || mpc_sample_sdk::event::shift()
        || mpc_sample_sdk::event::erase()
    {
        return false;
    }
    let shift = surface + 0x2250;
    let mut held = [1u8];
    if !image::read(shift + 0x50, &mut held) || held != [0] {
        return false;
    }
    unsafe {
        let visible = |offset| {
            image::int_of_pointer(
                base + image::abi_offset(0x112fd50, 0x11c1890),
                page + offset,
            ) != 0
        };
        if !visible(image::abi_offset(0x2bb8, 0x2c90))
            || !visible(image::abi_offset(0x3258, 0x3360))
        {
            return false;
        }
        if at_target() && zoom_matches(page, frames, span, anchor) {
            return true;
        }
        let set_button = base + image::abi_offset(0x13904f0, 0x1425600);
        image::void_of_pointer_value(set_button, shift, 1);
        let zoom = visible(image::abi_offset(0x2f08, 0x2ff8))
            && visible(image::abi_offset(0x35a8, 0x36c8));
        if zoom {
            let knob: unsafe extern "C" fn(usize, f32) =
                std::mem::transmute(base + image::abi_offset(0x13bb930, 0x145c8a0));
            // First cross the pickup point while the zoom labels are visible.
            let control = if matches!(req.edge, Some(ZoomEdge::End)) {
                0x1b18
            } else {
                0x1ac0
            };
            let values = if anchor.is_some() && at_target() {
                [
                    target,
                    if target < 0.5 {
                        target + 0.02
                    } else {
                        target - 0.02
                    },
                    target,
                ]
            } else {
                [0., 1., target]
            };
            for value in values {
                knob(surface + control, value);
            }
        }
        image::void_of_pointer_value(set_button, shift, 0);
        // The next paint confirms the visible window after the stock pickup settles.
        zoom
    }
}

fn read_slices(object: usize, frames: u32) -> Option<Vec<Slice>> {
    let list = slice::slice_count(object)?;
    let mut ranges = Vec::with_capacity(list.count as usize);
    for index in 0..list.count as usize {
        let slice = image::read_pointer(list.begin.checked_add(index * 8)?)?;
        // SDK 0.7.4 slice.rs documents these exact frame fields; Snapshot hides its ranges.
        let start = image::read_u32(slice.checked_add(0x78)?)?;
        let end = image::read_u32(slice.checked_add(0xd0)?)?;
        if start >= end
            || end > frames
            || ranges
                .last()
                .is_some_and(|last: &Slice| last.start >= start)
        {
            return None;
        }
        ranges.push(Slice { start, end });
    }
    Some(ranges)
}

#[cfg(not(feature = "am-mod"))]
mpc_sample_sdk::export_mod!(Chop);
