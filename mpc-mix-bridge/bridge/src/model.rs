use serde::{Deserialize, Serialize};
use std::sync::{Arc, Condvar, Mutex};
use std::time::{Duration, Instant, SystemTime, UNIX_EPOCH};

pub const BINS: usize = 512;

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Slice {
    pub start: u32,
    pub end: u32,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Sample {
    #[serde(skip_serializing_if = "Option::is_none", default)]
    pub amp_env: Option<crate::amp_env::AmpEnv>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub sample_points: Option<crate::smpl::Points>,
    pub id: String,
    pub name: String,
    pub frames: u32,
    pub channels: u16,
    pub sample_rate: u32,
    pub trim: Option<Slice>,
    pub slices: Vec<Slice>,
    pub peaks: Vec<[f32; 2]>,
    pub waveform_status: String,
}

#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct Pad {
    pub index: u8,
    pub sample: Option<Sample>,
}

#[derive(Clone, Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct Snapshot {
    pub api_version: u8,
    pub detail_wave: bool,
    pub pcm_wave: bool,
    pub pcm_any_pad: bool,
    pub edge_zoom: bool,
    pub amp_controls: bool,
    pub native_methods: bool,
    pub wet_buffer_frames: u16,
    pub local_pad_level: bool,
    pub mixer_solo: bool,
    pub pad_insert: bool,
    pub master_audio: bool,
    pub master_insert: bool,
    pub pre_monitor_master: bool,
    pub master_spectrum: bool,
    pub sequence_clock: bool,
    pub record_replay: bool,
    pub push_on_change: bool,
    pub remote_chop: bool,
    pub close_chop: bool,
    pub marker_editing: bool,
    pub chop_kind: Option<i32>,
    pub wave_view: Option<Slice>,
    pub selected_slice: Option<u8>,
    pub slice_hit: Option<u8>,
    pub slice_hit_serial: u64,
    pub session_id: String,
    pub revision: u64,
    pub observation: u64,
    pub source: String,
    pub read_only: bool,
    pub save_supported: bool,
    pub selected_pad: Option<u8>,
    pub instrument_focus: Option<u8>,
    pub empty_slots: Vec<Option<bool>>,
    pub mixer_pads: Vec<Pad>,
    pub bank_sample_names: Vec<Option<String>>,
    pub chop_mode: bool,
    pub pads: Vec<Pad>,
    pub status: String,
    pub observed_age_ms: u64,
    pub stale: bool,
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub struct ChopTarget {
    pub(crate) session_id: String,
    pub(crate) pad: u8,
    pub(crate) sample_id: String,
    pub(crate) frames: u32,
}
impl Snapshot {
    pub fn sample(&self, pad: u8) -> Option<&Sample> {
        self.pads
            .iter()
            .chain(&self.mixer_pads)
            .find(|p| p.index == pad)
            .and_then(|p| p.sample.as_ref())
    }
}
impl ChopTarget {
    pub fn frames(&self) -> u32 {
        self.frames
    }
    pub fn matches_pad(&self, pad: u8, sample: &Sample) -> bool {
        self.pad == pad && sample.id == self.sample_id && sample.frames == self.frames
    }
    pub fn matches(&self, state: &Snapshot) -> bool {
        state.session_id == self.session_id
            && state.selected_pad == Some(self.pad)
            && state
                .sample(self.pad)
                .is_some_and(|s| self.matches_pad(self.pad, s))
    }
}
#[derive(Copy, Clone, Deserialize)]
pub enum ZoomEdge {
    Start,
    End,
}

#[derive(Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub struct MethodRequest {
    pub amp: Option<crate::amp_env::Edit>,
    pub target: ChopTarget,
    pub revision: u64,
    pub method: String,
    pub span: Option<u32>,
    pub edge: Option<ZoomEdge>,
    pub index: Option<u8>,
}
pub struct Store {
    #[cfg(feature = "firmware-1-4")]
    pub native_flatten: Option<crate::native_flatten::Job>,
    #[cfg(feature = "firmware-1-4")]
    pub native_flatten_busy: bool,
    pub smpl_busy_until: Option<Instant>,
    pub smpl_job: Option<crate::smpl::Job>,
    pub method_request: Option<(MethodRequest, Instant, std::sync::mpsc::SyncSender<bool>)>,
    pub wave_request: Option<crate::wave::Request>,
    pub pcm_requests: std::collections::VecDeque<crate::wave::Request>,
    pub chop_request: Option<(Instant, ChopTarget, bool)>,
    snapshot: Snapshot,
    pub changed: Arc<Condvar>,
    observed: Option<Instant>,
    pub writer: crate::write::Writer,
}

pub type Shared = Arc<Mutex<Store>>;

impl Store {
    #[cfg(feature = "am-mod")]
    pub fn invalidate_session(&mut self) {
        let epoch = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap_or_default()
            .as_nanos();
        self.snapshot.session_id = format!("am-{epoch:x}");
        self.snapshot.revision = self.snapshot.revision.wrapping_add(1);
        self.snapshot.selected_pad = None;
        self.snapshot.stale = true;
        for pad in &mut self.snapshot.pads {
            pad.sample = None;
        }
        for pad in &mut self.snapshot.mixer_pads {
            pad.sample = None;
        }
        self.method_request = None;
        self.chop_request = None;
        self.wave_request = None;
        self.pcm_requests.clear();
        self.smpl_job = None;
        self.smpl_busy_until = None;
        self.changed.notify_all();
    }
    pub fn new(source: &str) -> Shared {
        let epoch = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .unwrap_or_default()
            .as_nanos();
        Arc::new(Mutex::new(Self {
            changed: Arc::new(Condvar::new()),
            snapshot: Snapshot {
                api_version: 1,
                detail_wave: cfg!(feature = "firmware"),
                pcm_wave: cfg!(feature = "firmware"),
                pcm_any_pad: cfg!(feature = "firmware"),
                edge_zoom: cfg!(feature = "sd-chop-editor"),
                amp_controls: cfg!(all(
                    feature = "sd-chop-editor",
                    not(feature = "firmware-1-4")
                )),
                native_methods: cfg!(feature = "sd-chop-editor"),
                local_pad_level: false,
                mixer_solo: false,
                pad_insert: false,
                master_audio: false,
                master_insert: false,
                pre_monitor_master: false,
                master_spectrum: false,
                sequence_clock: false,
                record_replay: false,
                push_on_change: true,
                remote_chop: false,
                close_chop: false,
                marker_editing: false,
                chop_kind: None,
                wave_view: None,
                selected_slice: None,
                slice_hit: None,
                slice_hit_serial: 0,
                wet_buffer_frames: if matches!(source, "sd-fx-pilot" | "emulator") {
                    1024
                } else {
                    0
                },
                session_id: format!("{epoch:x}-{:x}", std::process::id()),
                revision: 0,
                observation: 0,
                source: source.into(),
                read_only: true,
                save_supported: false,
                selected_pad: None,
                instrument_focus: None,
                empty_slots: vec![],
                mixer_pads: vec![],
                bank_sample_names: vec![],
                chop_mode: false,
                pads: (0..16)
                    .map(|index| Pad {
                        index,
                        sample: None,
                    })
                    .collect(),
                status: "Open the Sample page on the MPC".into(),
                observed_age_ms: 0,
                stale: true,
            },
            observed: None,
            chop_request: None,
            wave_request: None,
            pcm_requests: Default::default(),
            #[cfg(feature = "firmware-1-4")]
            native_flatten: None,
            #[cfg(feature = "firmware-1-4")]
            native_flatten_busy: false,
            smpl_busy_until: None,
            smpl_job: None,
            method_request: None,
            writer: crate::write::Writer::default(),
        }))
    }

    pub fn revision(&self) -> u64 {
        self.snapshot.revision
    }

    pub fn read(&self) -> Snapshot {
        let mut snapshot = self.snapshot.clone();
        #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
        {
            snapshot.pre_monitor_master = mpc_sample_sdk::audio::monitor_active();
        }
        snapshot.observed_age_ms = self.observed.map_or(u64::MAX, |t| {
            t.elapsed().as_millis().min(u128::from(u64::MAX)) as u64
        });
        snapshot.stale = self
            .observed
            .is_none_or(|t| t.elapsed() > Duration::from_secs(3));
        snapshot
    }

    pub fn enable_controls(&mut self, insert: bool) {
        self.snapshot.pad_insert = insert;
        self.snapshot.master_audio = insert
            && cfg!(all(
                feature = "firmware",
                target_os = "linux",
                target_arch = "aarch64"
            ));
        self.snapshot.master_spectrum = self.snapshot.master_audio;
        self.snapshot.master_insert = self.snapshot.master_audio;
        self.snapshot.sequence_clock = self.snapshot.master_audio && cfg!(feature = "firmware-1-4");
        self.snapshot.record_replay = insert;
        self.snapshot.local_pad_level = insert;
        self.snapshot.mixer_solo = self.snapshot.master_audio;
        self.snapshot.remote_chop = true;
        self.snapshot.close_chop = true;
        #[cfg(feature = "am-mod")]
        {
            self.snapshot.remote_chop = false;
            self.snapshot.close_chop = false;
        }
    }

    #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
    pub(crate) fn matches_master_audio(&self, session: &str) -> bool {
        self.snapshot.master_audio && self.snapshot.session_id == session
    }

    pub fn enable_writes(&mut self, enabled: bool) {
        self.snapshot.marker_editing = enabled
            && cfg!(feature = "sd-chop-editor")
            && self.snapshot.source == "sd-fx-pilot"
            && self.snapshot.pad_insert;
        self.snapshot.read_only =
            !(self.snapshot.marker_editing || enabled && self.snapshot.source == "emulator");
    }

    pub fn chop_focus(
        &mut self,
        kind: Option<i32>,
        selected: Option<u8>,
        hit: Option<u8>,
        serial: u64,
        view: Option<Slice>,
    ) {
        if (
            self.snapshot.chop_kind,
            self.snapshot.selected_slice,
            self.snapshot.slice_hit,
            self.snapshot.slice_hit_serial,
        ) != (kind, selected, hit, serial)
            || self.snapshot.wave_view != view
        {
            self.snapshot.wave_view = view;
            self.snapshot.chop_kind = kind;
            self.snapshot.selected_slice = selected;
            self.snapshot.slice_hit = hit;
            self.snapshot.slice_hit_serial = serial;
            self.snapshot.revision += 1;
            self.changed.notify_all();
        }
    }

    pub fn instrument_inventory(
        &mut self,
        focus: Option<u8>,
        slots: Vec<Option<bool>>,
        names: Vec<Option<String>>,
    ) {
        if self.snapshot.instrument_focus != focus
            || self.snapshot.empty_slots != slots
            || self.snapshot.bank_sample_names != names
        {
            self.snapshot.instrument_focus = focus;
            self.snapshot
                .mixer_pads
                .retain(|p| slots.get(usize::from(p.index)) == Some(&Some(false)));
            self.snapshot.empty_slots = slots;
            self.snapshot.bank_sample_names = names;
            self.snapshot.revision += 1;
            self.changed.notify_all();
        }
    }

    fn update_pads(&mut self, pads: Vec<Pad>, selected: Option<u8>) -> bool {
        let (pads, mut mixer_pads): (Vec<_>, Vec<_>) = pads.into_iter().partition(|p| p.index < 16);
        mixer_pads.retain_mut(|p| {
            let Some(sample) = &mut p.sample else {
                return false;
            };
            if Some(p.index) != selected {
                sample.peaks.clear();
            }
            true
        });
        if self.snapshot.pads == pads && self.snapshot.mixer_pads == mixer_pads {
            return false;
        }
        self.snapshot.pads = pads;
        self.snapshot.mixer_pads = mixer_pads;
        true
    }

    #[cfg(feature = "firmware-1-4")]
    pub fn publish_browser_pads(&mut self, pads: Vec<Pad>) {
        let changed = self.update_pads(pads, self.snapshot.selected_pad);
        // Browser observations are valid for the mixer. Chop needs a live Sample paint.
        let was_observed = self.observed.take().is_some();
        if changed || was_observed {
            self.snapshot.revision += 1;
            self.changed.notify_all();
        }
    }

    pub fn publish(&mut self, pads: Vec<Pad>, selected: Option<u8>, status: &str, chop_mode: bool) {
        let pads_changed = self.update_pads(pads, selected);
        self.snapshot.observation = self.snapshot.observation.saturating_add(1);
        self.observed = Some(Instant::now());
        if pads_changed
            || self.snapshot.selected_pad != selected
            || self.snapshot.status != status
            || self.snapshot.chop_mode != chop_mode
        {
            self.snapshot.revision += 1;
            self.snapshot.selected_pad = selected;
            self.snapshot.status = status.into();
            self.snapshot.chop_mode = chop_mode;
            self.changed.notify_all();
        }
    }
}

// One bounded UI-thread copy is fed here; no firmware pointers reach a worker.
pub struct Peaks {
    frames: u32,
    channels: u16,
    cells: usize,
    values: Vec<[f32; 2]>,
}

impl Peaks {
    pub fn new(frames: u32, channels: u16) -> Option<Self> {
        (frames > 0 && matches!(channels, 1 | 2)).then(|| Self {
            frames,
            channels,
            cells: 0,
            values: vec![[f32::INFINITY, f32::NEG_INFINITY]; BINS.min(frames as usize)],
        })
    }

    pub fn cells(&self) -> usize {
        self.cells
    }

    pub fn push(&mut self, audio: &[f32]) -> bool {
        let max = self.frames as usize * usize::from(self.channels);
        if self.cells + audio.len() > max {
            return false;
        }
        for (index, value) in audio.iter().enumerate() {
            let frame = (self.cells + index) / usize::from(self.channels);
            let bin = frame * self.values.len() / self.frames as usize;
            let value = if value.is_finite() {
                value.clamp(-1.0, 1.0)
            } else {
                0.0
            };
            self.values[bin][0] = self.values[bin][0].min(value);
            self.values[bin][1] = self.values[bin][1].max(value);
        }
        self.cells += audio.len();
        true
    }

    pub fn finish(&self) -> Option<Vec<[f32; 2]>> {
        (self.cells == self.frames as usize * usize::from(self.channels))
            .then(|| self.values.clone())
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn peaks_include_stereo_transients_at_chunk_boundaries() {
        let mut peaks = Peaks::new(1024, 2).unwrap();
        let mut audio = vec![0.0; 2048];
        audio[1023] = -0.9;
        audio[1024] = 0.75;
        assert!(peaks.push(&audio[..1024]));
        assert!(peaks.finish().is_none());
        assert!(peaks.push(&audio[1024..]));
        let result = peaks.finish().unwrap();
        assert_eq!(result[255][0], -0.9);
        assert_eq!(result[256][1], 0.75);
        assert!(!peaks.push(&[1.0]));
    }

    #[test]
    fn invalid_geometry_and_nonfinite_audio_are_safe() {
        assert!(Peaks::new(0, 1).is_none());
        assert!(Peaks::new(1, 3).is_none());
        let mut peaks = Peaks::new(2, 1).unwrap();
        assert!(peaks.push(&[f32::NAN, f32::INFINITY]));
        assert_eq!(peaks.finish().unwrap(), vec![[0.0, 0.0]; 2]);
    }

    #[test]
    fn unipolar_audio_preserves_its_actual_minimum() {
        let mut peaks = Peaks::new(2, 1).unwrap();
        assert!(peaks.push(&[0.2, 0.3]));
        assert_eq!(peaks.finish().unwrap(), vec![[0.2, 0.2], [0.3, 0.3]]);
    }

    #[test]
    fn selection_changes_increment_revision_and_restart_changes_session() {
        let shared = Store::new("test");
        let mut store = shared.lock().unwrap();
        assert!(store.read().stale);
        store.publish(vec![], Some(0), "ready", false);
        assert!(!store.read().stale);
        let revision = store.read().revision;
        store.publish(vec![], Some(0), "ready", false);
        assert_eq!(store.read().revision, revision);
        store.publish(vec![], Some(1), "ready", false);
        assert_eq!(store.read().revision, revision + 1);
        assert_ne!(
            store.read().session_id,
            Store::new("test").lock().unwrap().read().session_id
        );
    }

    #[cfg(feature = "am-mod")]
    #[test]
    fn am_project_invalidation_revokes_the_previous_session_and_queued_navigation() {
        let shared = Store::new("sd-fx-pilot");
        let mut state = shared.lock().unwrap();
        state.publish(vec![], Some(0), "ready", false);
        let old = state.read().session_id;
        let revision = state.read().revision;
        state.chop_request = Some((
            Instant::now(),
            super::ChopTarget {
                session_id: old.clone(),
                pad: 0,
                sample_id: "old".into(),
                frames: 128,
            },
            true,
        ));
        state.invalidate_session();
        let next = state.read();
        assert_ne!(old, next.session_id);
        assert!(next.revision > revision);
        assert!(next.selected_pad.is_none() && state.chop_request.is_none());
        assert!(
            next.pads
                .iter()
                .chain(&next.mixer_pads)
                .all(|p| p.sample.is_none())
        );
        state.enable_controls(true);
        assert!(
            !state.read().remote_chop && !state.read().close_chop && !state.read().sequence_clock
        );
    }

    #[cfg(feature = "firmware-1-4")]
    #[test]
    fn browser_publishes_pad_changes_without_extending_chop_observation() {
        let shared = Store::new("test");
        let mut store = shared.lock().unwrap();
        store.publish(vec![], Some(4), "ready", false);
        let before = store.read();
        let pads = vec![Pad {
            index: 4,
            sample: Some(Sample {
                id: "sample-1".into(),
                name: "Browser Load".into(),
                frames: 480,
                channels: 1,
                sample_rate: 48_000,
                sample_points: None,
                amp_env: None,
                trim: None,
                slices: vec![],
                peaks: vec![],
                waveform_status: String::new(),
            }),
        }];
        store.publish_browser_pads(pads.clone());
        let after = store.read();
        assert_eq!(after.sample(4).unwrap().name, "Browser Load");
        assert_eq!(after.revision, before.revision + 1);
        assert_eq!(after.selected_pad, before.selected_pad);
        assert_eq!(after.observation, before.observation);
        assert!(after.stale);
        store.publish_browser_pads(pads);
        assert_eq!(store.read().revision, after.revision);
    }
}
