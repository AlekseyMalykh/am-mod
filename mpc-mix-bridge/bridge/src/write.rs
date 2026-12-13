use crate::model::{Slice, Snapshot};
use serde::{Deserialize, Serialize};
use std::collections::VecDeque;
use std::io::{Read, Seek, SeekFrom};
use std::path::PathBuf;
use std::time::{Duration, Instant};

#[derive(Clone, Debug, PartialEq, Deserialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub struct MarkerRequest {
    pub request_id: String,
    pub session_id: String,
    pub sample_id: String,
    pub pad: u8,
    pub frames: u32,
    pub end_frame: Option<u32>,
    pub expected_revision: u64,
    pub expected_slices: Vec<Slice>,
    pub positions: Vec<u32>,
}

impl MarkerRequest {
    pub fn edit_end(&self) -> u32 {
        self.end_frame.unwrap_or(self.frames)
    }
}

#[derive(Clone, Debug, Serialize)]
#[serde(rename_all = "camelCase")]
pub struct WriteResult {
    pub request_id: String,
    pub status: String,
    pub message: String,
    pub revision: Option<u64>,
    pub positions: Vec<u32>,
    pub persisted: Option<bool>,
}

struct Job {
    request: MarkerRequest,
    result: WriteResult,
    created: Instant,
    path: Option<PathBuf>,
}

#[derive(Default)]
pub struct Writer {
    jobs: VecDeque<Job>,
}

pub fn validate(request: &MarkerRequest, state: &Snapshot) -> Result<(), &'static str> {
    if state.read_only {
        return Err("read_only");
    }
    if request.request_id.is_empty()
        || request.request_id.len() > 96
        || !request
            .request_id
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || b"-_".contains(&b))
    {
        return Err("invalid_request_id");
    }
    if request.session_id != state.session_id {
        return Err("session_changed");
    }
    if state.selected_pad != Some(request.pad) {
        return Err("pad_changed");
    }
    let sample = state.sample(request.pad).ok_or("sample_unavailable")?;
    if sample.id != request.sample_id || sample.frames != request.frames {
        return Err("sample_changed");
    }
    if request.expected_revision != state.revision || request.expected_slices != sample.slices {
        return Err("revision_conflict");
    }
    if !state.chop_mode {
        return Err("open_chop_first");
    }
    if state.marker_editing && request.end_frame.is_none() {
        return Err("missing_end_frame");
    }
    if state.marker_editing && sample.slices.windows(2).any(|s| s[0].end != s[1].start) {
        return Err("custom_ranges_protected");
    }
    let end = request.edit_end();
    if state.marker_editing && request.positions.len() > 16
        || end > request.frames
        || request.frames == 0
        || request.positions.is_empty()
        || request.positions.len() > 128
        || request.positions.iter().any(|p| *p >= end)
        || request.positions.windows(2).any(|v| v[0] >= v[1])
    {
        return Err("invalid_positions");
    }
    Ok(())
}

impl Writer {
    pub fn submit(
        &mut self,
        request: MarkerRequest,
        state: &Snapshot,
    ) -> Result<WriteResult, &'static str> {
        if let Some(job) = self
            .jobs
            .iter()
            .find(|j| j.request.request_id == request.request_id)
        {
            return if job.request == request {
                Ok(job.result.clone())
            } else {
                Err("request_id_conflict")
            };
        }
        validate(&request, state)?;
        if self
            .jobs
            .iter()
            .any(|j| matches!(j.result.status.as_str(), "queued" | "applying"))
        {
            return Err("writer_busy");
        }
        while self.jobs.len() >= 32 {
            self.jobs.pop_front();
        }
        let result = WriteResult {
            request_id: request.request_id.clone(),
            status: "queued".into(),
            message: "Waiting for the native UI thread".into(),
            revision: None,
            positions: request.positions.clone(),
            persisted: None,
        };
        self.jobs.push_back(Job {
            request,
            result: result.clone(),
            created: Instant::now(),
            path: None,
        });
        Ok(result)
    }

    pub fn take(&mut self) -> Option<MarkerRequest> {
        for job in &mut self.jobs {
            if job.result.status != "queued" {
                continue;
            }
            if job.created.elapsed() > Duration::from_secs(3) {
                job.result.status = "rejected".into();
                job.result.message = "ui_timeout".into();
                continue;
            }
            job.result.status = "applying".into();
            return Some(job.request.clone());
        }
        None
    }

    pub fn finish(&mut self, id: &str, outcome: Result<u64, &str>) {
        if let Some(job) = self.jobs.iter_mut().find(|j| j.request.request_id == id) {
            match outcome {
                Ok(revision) => {
                    job.result.status = "applied".into();
                    job.result.message = "Native marker readback verified".into();
                    job.result.revision = Some(revision);
                }
                Err(message) => {
                    job.result.status = "rejected".into();
                    job.result.message = message.into();
                }
            }
        }
    }

    pub fn track_file(&mut self, id: &str, path: Option<PathBuf>) {
        if let Some(job) = self
            .jobs
            .iter_mut()
            .find(|job| job.request.request_id == id)
        {
            job.path = path;
        }
    }

    pub fn result(&mut self, id: &str) -> Option<WriteResult> {
        if let Some(job) = self.jobs.iter_mut().find(|j| j.request.request_id == id) {
            if job.result.status == "queued" && job.created.elapsed() > Duration::from_secs(3) {
                job.result.status = "rejected".into();
                job.result.message = "ui_timeout".into();
            }
            let mut result = job.result.clone();
            if result.status == "applied" {
                result.persisted = job.path.as_ref().map(|path| {
                    persisted_markers(path, &job.request.positions, job.request.edit_end())
                });
            }
            return Some(result);
        }
        None
    }
}

pub fn persisted_markers(path: &std::path::Path, positions: &[u32], frames: u32) -> bool {
    fn inspect(path: &std::path::Path, positions: &[u32], frames: u32) -> Option<bool> {
        let mut file = std::fs::File::open(path).ok()?;
        let length = file.metadata().ok()?.len();
        let mut header = [0; 12];
        file.read_exact(&mut header).ok()?;
        if &header[..4] != b"RIFF" || &header[8..] != b"WAVE" {
            return None;
        }
        for _ in 0..64 {
            let mut chunk = [0; 8];
            file.read_exact(&mut chunk).ok()?;
            let size = u32::from_le_bytes(chunk[4..].try_into().ok()?) as u64;
            let at = file.stream_position().ok()?;
            if at.checked_add(size)? > length {
                return None;
            }
            if &chunk[..4] == b"atem" {
                if size > 128 * 1024 {
                    return None;
                }
                let mut bytes = vec![0; size as usize];
                file.read_exact(&mut bytes).ok()?;
                let json: serde_json::Value = serde_json::from_slice(&bytes).ok()?;
                let value = json.get("value0")?;
                if value.get("Num slices")?.as_u64()? != positions.len() as u64 {
                    return Some(false);
                }
                for (index, start) in positions.iter().enumerate() {
                    let slice = value.get(format!("Slice {index}"))?;
                    if slice.get("Start")?.as_u64()? != u64::from(*start)
                        || slice.get("End")?.as_u64()?
                            != u64::from(positions.get(index + 1).copied().unwrap_or(frames))
                    {
                        return Some(false);
                    }
                }
                return Some(true);
            }
            file.seek(SeekFrom::Start(
                at.checked_add(size)?.checked_add(size & 1)?,
            ))
            .ok()?;
        }
        None
    }
    inspect(path, positions, frames).unwrap_or(false)
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::model::{Pad, Sample, Store};
    fn fixture() -> (Snapshot, MarkerRequest) {
        let store = Store::new("emulator");
        let mut store = store.lock().unwrap();
        store.enable_writes(true);
        let slices = vec![Slice {
            start: 0,
            end: 1000,
        }];
        store.publish(
            vec![Pad {
                index: 0,
                sample: Some(Sample {
                    sample_points: None,
                    amp_env: None,
                    id: "sample-1".into(),
                    name: "test".into(),
                    frames: 1000,
                    channels: 1,
                    sample_rate: 44100,
                    trim: None,
                    slices: slices.clone(),
                    peaks: vec![],
                    waveform_status: "ready".into(),
                }),
            }],
            Some(0),
            "ready",
            true,
        );
        let state = store.read();
        let request = MarkerRequest {
            request_id: "req-1".into(),
            session_id: state.session_id.clone(),
            sample_id: "sample-1".into(),
            pad: 0,
            frames: 1000,
            end_frame: None,
            expected_revision: state.revision,
            expected_slices: slices,
            positions: vec![0, 250, 500, 750],
        };
        (state, request)
    }
    #[test]
    fn validates_complete_marker_replacement_before_any_native_call() {
        let (state, request) = fixture();
        assert!(validate(&request, &state).is_ok());
        for positions in [vec![], vec![0, 0], vec![300, 100], vec![1000], vec![0; 129]] {
            let mut bad = request.clone();
            bad.positions = positions;
            assert_eq!(validate(&bad, &state), Err("invalid_positions"));
        }
    }
    #[test]
    fn hardware_chop_preserves_cropped_ends_and_refuses_invalid_geometry() {
        let (mut state, mut request) = fixture();
        state.marker_editing = true;
        assert_eq!(validate(&request, &state), Err("missing_end_frame"));
        request.end_frame = Some(990);
        assert!(validate(&request, &state).is_ok());
        request.end_frame = Some(750);
        assert_eq!(validate(&request, &state), Err("invalid_positions"));
        request.end_frame = Some(1001);
        assert_eq!(validate(&request, &state), Err("invalid_positions"));
        request.end_frame = Some(990);
        request.expected_slices = vec![
            Slice { start: 0, end: 25 },
            Slice {
                start: 27,
                end: 990,
            },
        ];
        state.pads[0].sample.as_mut().unwrap().slices = request.expected_slices.clone();
        assert_eq!(validate(&request, &state), Err("custom_ranges_protected"));
    }
    #[test]
    fn rejects_wrong_pad_sample_revision_and_session() {
        let (mut state, request) = fixture();
        state.selected_pad = Some(1);
        assert_eq!(validate(&request, &state), Err("pad_changed"));
        state.selected_pad = Some(0);
        state.revision += 1;
        assert_eq!(validate(&request, &state), Err("revision_conflict"));
        state.revision -= 1;
        state.session_id.push('x');
        assert_eq!(validate(&request, &state), Err("session_changed"));
    }
    #[test]
    fn commands_are_idempotent_and_executed_only_once() {
        let (state, request) = fixture();
        let mut writer = Writer::default();
        assert_eq!(
            writer.submit(request.clone(), &state).unwrap().status,
            "queued"
        );
        assert_eq!(
            writer.submit(request.clone(), &state).unwrap().status,
            "queued"
        );
        assert!(writer.take().is_some());
        assert!(writer.take().is_none());
        writer.finish(&request.request_id, Ok(9));
        assert_eq!(writer.submit(request, &state).unwrap().revision, Some(9));
    }
    #[test]
    fn expired_requests_never_run_when_the_ui_wakes_late() {
        let (state, request) = fixture();
        let mut writer = Writer::default();
        writer.submit(request.clone(), &state).unwrap();
        writer.jobs[0].created = Instant::now() - Duration::from_secs(4);
        assert!(writer.take().is_none());
        assert_eq!(
            writer.result(&request.request_id).unwrap().message,
            "ui_timeout"
        );
    }
    #[test]
    fn physical_and_demo_sources_cannot_enable_writes() {
        for source in ["demo", "device-unverified", "sd-fx-pilot"] {
            let store = Store::new(source);
            let mut store = store.lock().unwrap();
            store.enable_writes(true);
            assert!(store.read().read_only);
        }
    }

    #[test]
    fn switched_sample_and_changed_native_ranges_reject_queued_intent() {
        let (mut state, request) = fixture();
        state.pads[0].sample.as_mut().unwrap().id = "replacement".into();
        assert_eq!(validate(&request, &state), Err("sample_changed"));
        state.pads[0].sample.as_mut().unwrap().id = request.sample_id.clone();
        state.pads[0].sample.as_mut().unwrap().slices[0].end -= 1;
        assert_eq!(validate(&request, &state), Err("revision_conflict"));
    }

    #[test]
    fn reused_ids_and_concurrent_writes_cannot_replace_queued_edit() {
        let (state, request) = fixture();
        let mut writer = Writer::default();
        writer.submit(request.clone(), &state).unwrap();
        let mut other = request.clone();
        other.positions = vec![0, 500];
        assert_eq!(
            writer.submit(other.clone(), &state).unwrap_err(),
            "request_id_conflict"
        );
        other.request_id = "other".into();
        assert_eq!(writer.submit(other, &state).unwrap_err(), "writer_busy");
        assert_eq!(writer.take().unwrap(), request);
    }

    #[test]
    fn persistence_requires_exact_saved_starts_and_ends_and_valid_chunks() {
        let path =
            std::env::temp_dir().join(format!("mpc-chop-persistence-{}.wav", std::process::id()));
        let json = br#"{"value0":{"Num slices":2,"Slice 0":{"Start":0,"End":500},"Slice 1":{"Start":500,"End":1000}}}"#;
        let mut wav = b"RIFF\0\0\0\0WAVEatem".to_vec();
        wav.extend_from_slice(&(json.len() as u32).to_le_bytes());
        wav.extend_from_slice(json);
        std::fs::write(&path, &wav).unwrap();
        assert!(persisted_markers(&path, &[0, 500], 1000));
        assert!(!persisted_markers(&path, &[0, 501], 1000));
        assert!(!persisted_markers(&path, &[0, 500], 999));
        assert!(!persisted_markers(&path, &[0], 1000));
        wav.truncate(wav.len() - 1);
        std::fs::write(&path, &wav).unwrap();
        assert!(!persisted_markers(&path, &[0, 500], 1000));
        std::fs::remove_file(path).unwrap();
    }
}
