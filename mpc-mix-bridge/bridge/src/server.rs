use crate::model::Shared;
use std::io::{self, Read, Write};
use std::net::{IpAddr, Ipv4Addr, SocketAddr, TcpListener, TcpStream};
use std::sync::Arc;
use std::sync::atomic::{AtomicUsize, Ordering};
use std::time::Duration;
use tungstenite::handshake::server::{Request, Response};

pub fn serve(store: Shared, address: SocketAddr) -> io::Result<()> {
    if !matches!(address.ip(), IpAddr::V4(ip) if ip == Ipv4Addr::LOCALHOST || ip == Ipv4Addr::new(192, 168, 155, 1))
    {
        return Err(io::Error::new(
            io::ErrorKind::PermissionDenied,
            "Only USB 192.168.155.1 or development loopback may be bound",
        ));
    }
    let listener = TcpListener::bind(address)?;
    serve_listener(store, listener)
}

pub fn serve_listener(store: Shared, listener: TcpListener) -> io::Result<()> {
    let address = listener.local_addr()?;
    if !matches!(address.ip(), IpAddr::V4(ip) if ip==Ipv4Addr::LOCALHOST || ip==Ipv4Addr::new(192,168,155,1))
    {
        return Err(io::Error::other("invalid passed listener address"));
    }
    eprintln!("Chop read-only bridge: http://{address}");
    let clients = Arc::new(AtomicUsize::new(0));
    for stream in listener.incoming() {
        let stream = stream?;
        // Keep room for events, waveform and control while all pads are connected.
        if clients.fetch_add(1, Ordering::AcqRel) >= crate::PAD_COUNT + 24 {
            clients.fetch_sub(1, Ordering::Release);
            continue;
        }
        let clients = clients.clone();
        let store = store.clone();
        let counted = clients.clone();
        if std::thread::Builder::new()
            .name("mpcmix-client".into())
            .spawn(move || {
                if let Err(error) = connection(stream, store) {
                    eprintln!("Chop client: {error}");
                }
                clients.fetch_sub(1, Ordering::Release);
            })
            .is_err()
        {
            counted.fetch_sub(1, Ordering::Release);
        }
    }
    Ok(())
}

fn connection(mut stream: TcpStream, store: Shared) -> io::Result<()> {
    stream.set_read_timeout(Some(Duration::from_secs(3)))?;
    stream.set_write_timeout(Some(Duration::from_secs(3)))?;
    // Peek without consuming bytes; tungstenite performs the WebSocket handshake.
    let mut header = [0_u8; 8192];
    let mut size;
    let start = std::time::Instant::now();
    loop {
        size = stream.peek(&mut header)?;
        if size == 0 {
            return Ok(());
        }
        if header[..size].windows(4).any(|v| v == b"\r\n\r\n") {
            break;
        }
        if size == header.len() {
            return reply(&mut stream, 431, r#"{"error":"headers_too_large"}"#, None);
        }
        if start.elapsed() > Duration::from_secs(3) {
            return Ok(());
        }
        std::thread::sleep(Duration::from_millis(5));
    }
    let header_end = header[..size]
        .windows(4)
        .position(|v| v == b"\r\n\r\n")
        .ok_or_else(|| io::Error::other("missing headers"))?
        + 4;
    let text = std::str::from_utf8(&header[..header_end]).map_err(io::Error::other)?;
    let first: Vec<_> = text
        .lines()
        .next()
        .unwrap_or("")
        .split_whitespace()
        .collect();
    if first.len() != 3 {
        return reply(&mut stream, 400, r#"{"error":"bad_request"}"#, None);
    }
    let origin = text
        .lines()
        .filter_map(|line| line.split_once(':'))
        .find(|(k, _)| k.eq_ignore_ascii_case("origin"))
        .map(|(_, v)| v.trim());
    let allowed = origin.filter(|origin| allowed_origin(origin, &stream));
    let websocket = first[0] == "GET"
        && (first[1] == "/api/events"
            || (first[1].starts_with("/api/master-insert/")
                || first[1].starts_with("/api/pad-audio/")
                || (first[1].starts_with("/api/pad-insert/")
                    || first[1].starts_with("/api/pad-level/")
                    || first[1].starts_with("/api/pad-record/"))))
        && (origin.is_none() || allowed.is_some());
    if !websocket {
        let mut consumed = vec![0; header_end];
        stream.read_exact(&mut consumed)?;
    }
    if origin.is_some() && allowed.is_none() {
        return reply(&mut stream, 403, r#"{"error":"origin_refused"}"#, None);
    }
    #[cfg(all(feature = "am-mod", target_os = "linux", target_arch = "aarch64"))]
    let _connection = if websocket {
        Some(crate::am_mod::ClientGuard::new())
    } else {
        None
    };
    if first[0] == "OPTIONS" {
        return reply(&mut stream, 204, "", allowed);
    }
    #[cfg(feature = "firmware-1-4")]
    if let Some(path) = first[1].strip_prefix("/api/native-flatten/")
        && first[0] == "POST"
    {
        use crate::native_flatten;
        if origin.is_some() || stream.peer_addr()?.ip() != stream.local_addr()?.ip() {
            return reply(&mut stream, 403, r#"{"error":"local_bridge_only"}"#, None);
        }
        let parts: Vec<_> = path.split('/').collect();
        let [session, pad, sample, frames] = parts.as_slice() else {
            return reply(&mut stream, 400, r#"{"error":"invalid_target"}"#, None);
        };
        let (Ok(pad), Ok(frames)) = (pad.parse::<u8>(), frames.parse::<u32>()) else {
            return reply(&mut stream, 400, r#"{"error":"invalid_target"}"#, None);
        };
        let target: crate::model::ChopTarget = serde_json::from_value(serde_json::json!({
            "sessionId":session, "pad":pad, "sampleId":sample, "frames":frames
        }))
        .map_err(io::Error::other)?;
        let lengths: Vec<_> = text
            .lines()
            .filter_map(|line| line.split_once(':'))
            .filter(|(k, _)| k.eq_ignore_ascii_case("content-length"))
            .collect();
        let [(_, value)] = lengths.as_slice() else {
            return reply(
                &mut stream,
                400,
                r#"{"error":"invalid_audio_length"}"#,
                None,
            );
        };
        let Some(length) = value
            .trim()
            .parse::<usize>()
            .ok()
            .filter(|n| (52..=native_flatten::MAX_BYTES).contains(n))
        else {
            return reply(
                &mut stream,
                400,
                r#"{"error":"invalid_audio_length"}"#,
                None,
            );
        };
        let mut bytes = vec![0; length];
        stream.set_read_timeout(Some(Duration::from_secs(12)))?;
        stream.read_exact(&mut bytes)?;
        let Some(pcm) = native_flatten::decode(&bytes) else {
            return reply(&mut stream, 400, r#"{"error":"invalid_wav"}"#, None);
        };
        drop(bytes);
        let (send, receive) = std::sync::mpsc::sync_channel(1);
        let deadline = std::time::Instant::now() + Duration::from_secs(12);
        {
            let mut store = store
                .lock()
                .map_err(|_| io::Error::other("snapshot poisoned"))?;
            if !native_flatten::accepts(&target, &store.read()) || store.native_flatten_busy {
                return reply(&mut stream, 409, r#"{"error":"pad_changed_or_busy"}"#, None);
            }
            store.native_flatten_busy = true;
            store.native_flatten = Some(native_flatten::Job {
                target,
                pcm,
                deadline,
                reply: send,
            });
        }
        return match receive.recv_timeout(Duration::from_secs(13)) {
            Ok(Ok(id)) => reply(
                &mut stream,
                200,
                &serde_json::json!({"sample":id}).to_string(),
                None,
            ),
            complete => {
                let mut store = store
                    .lock()
                    .map_err(|_| io::Error::other("snapshot poisoned"))?;
                if store
                    .native_flatten
                    .as_ref()
                    .is_some_and(|job| job.deadline == deadline)
                {
                    store.native_flatten = None;
                    store.native_flatten_busy = false;
                }
                let message = complete
                    .ok()
                    .and_then(Result::err)
                    .unwrap_or_else(|| "MPC replacement timed out".into());
                reply(
                    &mut stream,
                    409,
                    &serde_json::json!({"error":message}).to_string(),
                    None,
                )
            }
        };
    }
    if first[0] == "POST"
        && matches!(
            first[1],
            "/api/smpl"
                | "/api/markers"
                | "/api/chop/fine"
                | "/api/chop/method"
                | "/api/chop/open"
                | "/api/chop/close"
                | "/api/master"
                | "/api/mixer-solo"
        )
    {
        let headers: Vec<_> = text
            .lines()
            .filter_map(|line| line.split_once(':'))
            .collect();
        let lengths: Vec<_> = headers
            .iter()
            .filter(|(key, _)| key.eq_ignore_ascii_case("content-length"))
            .collect();
        if lengths.len() != 1
            || headers
                .iter()
                .any(|(key, _)| key.eq_ignore_ascii_case("transfer-encoding"))
        {
            return reply(
                &mut stream,
                400,
                r#"{"error":"invalid_content_length"}"#,
                allowed,
            );
        }
        let length = lengths[0]
            .1
            .trim()
            .parse::<usize>()
            .ok()
            .filter(|length| *length > 0 && *length <= 8192);
        let Some(length) = length else {
            return reply(
                &mut stream,
                400,
                r#"{"error":"invalid_body_size"}"#,
                allowed,
            );
        };
        let mut body = vec![0_u8; length];
        stream.read_exact(&mut body)?;
        if first[1] == "/api/mixer-solo" {
            #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
            {
                let Ok(request) = serde_json::from_slice::<crate::mixer_solo::Request>(&body)
                else {
                    return reply(&mut stream, 400, r#"{"error":"invalid_solo"}"#, allowed);
                };
                let state = store
                    .lock()
                    .map_err(|_| io::Error::other("snapshot poisoned"))?
                    .read();
                if state.mixer_solo {
                    if request.session_id != state.session_id {
                        return reply(&mut stream, 409, r#"{"error":"session_changed"}"#, allowed);
                    }
                    return match crate::pad_audio::update_solo(request) {
                        Ok(()) => reply(&mut stream, 200, r#"{"status":"accepted"}"#, allowed),
                        Err(code) => {
                            reply(&mut stream, code, r#"{"error":"solo_refused"}"#, allowed)
                        }
                    };
                }
            }
            return reply(&mut stream, 404, r#"{"error":"solo_unavailable"}"#, allowed);
        }
        if first[1] == "/api/smpl" {
            let Ok(request) = serde_json::from_slice::<crate::smpl::Request>(&body) else {
                return reply(
                    &mut stream,
                    400,
                    r#"{"error":"invalid_sample_edit"}"#,
                    allowed,
                );
            };
            let (send, recv) = std::sync::mpsc::sync_channel(1);
            let deadline = std::time::Instant::now() + Duration::from_secs(3);
            {
                let mut store = store
                    .lock()
                    .map_err(|_| io::Error::other("snapshot poisoned"))?;
                if store
                    .smpl_busy_until
                    .is_some_and(|until| until > std::time::Instant::now())
                    || !request.accepts(&store.read())
                {
                    return reply(
                        &mut stream,
                        409,
                        r#"{"error":"sample_changed_or_unavailable"}"#,
                        allowed,
                    );
                }
                store.smpl_busy_until = Some(deadline);
                store.smpl_job = Some(crate::smpl::Job {
                    request,
                    deadline,
                    reply: send,
                });
            }
            let result = recv.recv_timeout(Duration::from_millis(3300));
            {
                let mut store = store
                    .lock()
                    .map_err(|_| io::Error::other("snapshot poisoned"))?;
                if store.smpl_busy_until == Some(deadline) {
                    store.smpl_busy_until = None;
                    store.smpl_job = None;
                }
            }
            return match result {
                Ok(Ok(pad)) => reply(&mut stream, 200, &serde_json::json!({"status":"applied","destination":pad}).to_string(), allowed),
                result => reply(&mut stream, 409, &serde_json::json!({"error":result.ok().and_then(|r|r.err()).unwrap_or("sample_edit_unconfirmed")}).to_string(), allowed),
            };
        }
        if first[1] == "/api/master" {
            #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
            {
                let state = store
                    .lock()
                    .map_err(|_| io::Error::other("snapshot poisoned"))?
                    .read();
                if state.master_audio {
                    let Ok(request) = serde_json::from_slice::<crate::master::Request>(&body)
                    else {
                        return reply(&mut stream, 400, r#"{"error":"invalid_master"}"#, allowed);
                    };
                    if request.session_id != state.session_id {
                        return reply(&mut stream, 409, r#"{"error":"session_changed"}"#, allowed);
                    }
                    return if crate::master::update(&request).is_some() {
                        reply(&mut stream, 200, r#"{"status":"accepted"}"#, allowed)
                    } else {
                        reply(&mut stream, 400, r#"{"error":"invalid_master"}"#, allowed)
                    };
                }
            }
            return reply(
                &mut stream,
                404,
                r#"{"error":"master_unavailable"}"#,
                allowed,
            );
        }
        if matches!(first[1], "/api/chop/method" | "/api/chop/fine") {
            let Ok(request) = serde_json::from_slice::<crate::model::MethodRequest>(&body) else {
                return reply(&mut stream, 400, r#"{"error":"invalid_method"}"#, allowed);
            };
            if !(if let Some(edit) = request.amp {
                first[1] == "/api/chop/method"
                    && request.method == "Amp env"
                    && edit.valid()
                    && request.index.is_none()
                    && request.span.is_none()
                    && request.edge.is_none()
            } else if request.edge.is_some() {
                first[1] == "/api/chop/fine"
                    && request.method == "Match zoom"
                    && request.index.is_some_and(|i| i < 128)
                    && request
                        .span
                        .is_some_and(|n| n > 0 && n <= request.target.frames())
            } else if request.method == "Select slice" {
                first[1] == "/api/chop/method"
                    && request.index.is_some_and(|i| i < 128)
                    && request.span.is_none()
            } else if request.index.is_some() {
                false
            } else if first[1] == "/api/chop/fine" {
                (request.method == "Fine knobs" && request.span.is_none())
                    || (request.method == "Match zoom"
                        && request
                            .span
                            .is_some_and(|n| n > 0 && n <= request.target.frames()))
            } else {
                matches!(
                    request.method.as_str(),
                    "Manual"
                        | "Threshold"
                        | "Regions 4"
                        | "Regions 8"
                        | "Regions 16"
                        | "Open amp env"
                        | "Close amp env"
                )
            }) {
                return reply(&mut stream, 400, r#"{"error":"invalid_method"}"#, allowed);
            }
            let (send, recv) = std::sync::mpsc::sync_channel(1);
            {
                let mut s = store
                    .lock()
                    .map_err(|_| io::Error::other("snapshot poisoned"))?;
                let state = s.read();
                let supported = if first[1] == "/api/chop/fine" {
                    state.edge_zoom
                } else if matches!(
                    request.method.as_str(),
                    "Amp env" | "Open amp env" | "Close amp env"
                ) {
                    state.amp_controls
                } else {
                    state.native_methods
                };
                if !state.marker_editing
                    || !supported
                    || !state.chop_mode
                    || state.stale
                    || !request.target.matches(&state)
                    || (request.edge.is_some() && state.selected_slice != request.index)
                    || request.revision != state.revision
                    || s.method_request.is_some()
                {
                    return reply(
                        &mut stream,
                        409,
                        r#"{"error":"revision_conflict"}"#,
                        allowed,
                    );
                }
                s.method_request = Some((
                    request,
                    std::time::Instant::now() + Duration::from_secs(2),
                    send,
                ));
            }
            return if recv.recv_timeout(Duration::from_secs(2)) == Ok(true) {
                let state = store
                    .lock()
                    .map_err(|_| io::Error::other("snapshot poisoned"))?
                    .read();
                reply(
                    &mut stream,
                    200,
                    &serde_json::json!({"status":"applied","snapshot":state}).to_string(),
                    allowed,
                )
            } else {
                reply(
                    &mut stream,
                    409,
                    r#"{"error":"method_unconfirmed"}"#,
                    allowed,
                )
            };
        }
        if matches!(first[1], "/api/chop/open" | "/api/chop/close") {
            let Ok(target) = serde_json::from_slice::<crate::model::ChopTarget>(&body) else {
                return reply(&mut stream, 400, r#"{"error":"invalid_target"}"#, allowed);
            };
            let mut guard = store
                .lock()
                .map_err(|_| io::Error::other("snapshot poisoned"))?;
            let state = guard.read();
            if !state.remote_chop || !target.matches(&state) {
                return reply(&mut stream, 409, r#"{"error":"sample_changed"}"#, allowed);
            }
            let deadline = std::time::Instant::now() + Duration::from_secs(2);
            guard.chop_request = Some((deadline, target, first[1] == "/api/chop/open"));
            let queued = serde_json::json!({"status":"queued","observation":state.observation});
            drop(guard);
            return reply(&mut stream, 202, &queued.to_string(), allowed);
        }
        let Ok(request) = serde_json::from_slice::<crate::write::MarkerRequest>(&body) else {
            return reply(&mut stream, 400, r#"{"error":"invalid_request"}"#, allowed);
        };
        let mut store = store
            .lock()
            .map_err(|_| io::Error::other("snapshot poisoned"))?;
        let state = store.read();
        let result = store.writer.submit(request, &state);
        drop(store);
        return match result {
            Ok(result) => reply(&mut stream, 202, &serde_json::to_string(&result)?, allowed),
            Err(error) => reply(
                &mut stream,
                if error == "read_only" {
                    405
                } else if error.starts_with("invalid_") {
                    400
                } else {
                    409
                },
                &serde_json::json!({"error":error}).to_string(),
                allowed,
            ),
        };
    }
    if first[0] != "GET" {
        // Closing with unread request data can reset TCP before the client receives the 405.
        if let Some(length) = text
            .lines()
            .filter_map(|line| line.split_once(':'))
            .find(|(name, _)| name.eq_ignore_ascii_case("content-length"))
            .and_then(|(_, value)| value.trim().parse::<u64>().ok())
            .filter(|length| *length <= 8192)
        {
            io::copy(&mut (&mut stream).take(length), &mut io::sink())?;
        }
        return reply(
            &mut stream,
            405,
            r#"{"error":"read_only","message":"MPC writes and saves are disabled"}"#,
            allowed,
        );
    }
    #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
    if let Some(session) = first[1].strip_prefix("/api/master-insert/") {
        let valid = store
            .lock()
            .map_err(|_| io::Error::other("state lock"))?
            .matches_master_audio(session);
        if !valid {
            return reply(
                &mut stream,
                404,
                r#"{"error":"master_insert_unavailable"}"#,
                allowed,
            );
        }
        let has_flag = |name| {
            text.lines().any(|line| {
                line.split_once(':').is_some_and(|(key, value)| {
                    key.eq_ignore_ascii_case(name) && value.trim() == "1"
                })
            })
        };
        return crate::master_stream::connect(
            stream,
            has_flag("x-mpc-short-pcm"),
            has_flag("x-mpc-fast-master"),
            has_flag("x-mpc-stem-clock"),
        );
    }
    #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
    if first[1].starts_with("/api/pad-audio/")
        || first[1].starts_with("/api/pad-insert/")
        || first[1].starts_with("/api/pad-level/")
        || first[1].starts_with("/api/pad-record/")
    {
        let has_flag = |name: &str| {
            text.lines().any(|line| {
                line.split_once(':').is_some_and(|(key, value)| {
                    key.eq_ignore_ascii_case(name) && value.trim() == "1"
                })
            })
        };
        return crate::pad_audio::connect(
            stream,
            first[1],
            store,
            has_flag("x-mpc-stem-clock"),
            has_flag("x-mpc-flush"),
            has_flag("x-mpc-native-monitor"),
            has_flag("x-mpc-compact-pcm"),
            text.lines()
                .filter_map(|line| line.split_once(':'))
                .find(|(key, _)| key.eq_ignore_ascii_case("x-mpc-after-frame"))
                .and_then(|(_, value)| value.trim().parse::<u64>().ok()),
            has_flag("x-mpc-transport-trace"),
            has_flag("x-mpc-buffer-two-blocks"),
            has_flag("x-mpc-delta-pcm"),
            has_flag("x-mpc-short-pcm"),
            has_flag("x-mpc-aligned-insert"),
        );
    }
    if first[1] == "/api/events" {
        let callback = |_request: &Request, response: Response| Ok(response);
        let config = tungstenite::protocol::WebSocketConfig::default()
            .max_message_size(Some(4096))
            .max_frame_size(Some(4096));
        let mut ws = tungstenite::accept_hdr_with_config(stream, callback, Some(config))
            .map_err(io::Error::other)?;
        ws.get_mut().set_nodelay(true)?;
        ws.get_mut()
            .set_read_timeout(Some(Duration::from_millis(2)))?;
        let mut last = None;
        loop {
            let guard = store
                .lock()
                .map_err(|_| io::Error::other("snapshot poisoned"))?;
            let changed = guard.changed.clone();
            let (guard, _) = changed
                .wait_timeout_while(guard, Duration::from_secs(1), |s| {
                    Some(s.revision()) == last
                })
                .map_err(|_| io::Error::other("snapshot poisoned"))?;
            let snapshot = guard.read();
            last = Some(snapshot.revision);
            drop(guard);
            ws.send(tungstenite::Message::Text(
                serde_json::to_string(&snapshot)?.into(),
            ))
            .map_err(io::Error::other)?;
            match ws.read() {
                Ok(tungstenite::Message::Close(_)) => return Ok(()),
                Ok(tungstenite::Message::Text(_)) | Ok(tungstenite::Message::Binary(_)) => {
                    ws.send(tungstenite::Message::Text(
                        r#"{"error":"read_only"}"#.into(),
                    ))
                    .map_err(io::Error::other)?;
                }
                Ok(_) => {}
                Err(tungstenite::Error::Io(error))
                    if matches!(
                        error.kind(),
                        io::ErrorKind::WouldBlock | io::ErrorKind::TimedOut
                    ) => {}
                Err(error) => return Err(io::Error::other(error)),
            }
        }
    }
    if let Some(route) = first[1]
        .strip_prefix("/api/wave/")
        .or_else(|| first[1].strip_prefix("/api/pcm/"))
    {
        let parts: Vec<_> = route.split('/').collect();
        let [session, pad, sample, start, end] = parts.as_slice() else {
            return reply(&mut stream, 400, r#"{"error":"invalid_window"}"#, allowed);
        };
        let (Ok(pad), Ok(start), Ok(end)) = (pad.parse(), start.parse(), end.parse()) else {
            return reply(&mut stream, 400, r#"{"error":"invalid_window"}"#, allowed);
        };
        let (send, recv) = std::sync::mpsc::sync_channel(1);
        let pcm = first[1].starts_with("/api/pcm/");
        if pcm && u32::saturating_sub(end, start) > 65536 {
            return reply(&mut stream, 400, r#"{"error":"chunk_too_large"}"#, allowed);
        }
        let request = crate::wave::Request {
            pcm,
            session: session.to_string(),
            sample: sample.to_string(),
            pad,
            start,
            end,
            deadline: std::time::Instant::now() + Duration::from_secs(3),
            send,
        };
        {
            let mut guard = store
                .lock()
                .map_err(|_| io::Error::other("snapshot poisoned"))?;
            if !request.matches(&guard.read()) {
                return reply(
                    &mut stream,
                    409,
                    r#"{"error":"invalid_target_or_range"}"#,
                    allowed,
                );
            }
            if pcm {
                let now = std::time::Instant::now();
                guard.pcm_requests.retain(|queued| queued.deadline > now);
                if guard.pcm_requests.len() >= 16 {
                    return reply(&mut stream, 409, r#"{"error":"pcm_busy"}"#, allowed);
                }
                guard.pcm_requests.push_back(request);
            } else {
                guard.wave_request = Some(request);
            }
        }
        return match recv.recv_timeout(Duration::from_secs(3)) {
            Ok(Ok(detail)) => {
                let state = store
                    .lock()
                    .map_err(|_| io::Error::other("snapshot poisoned"))?
                    .read();
                if state.stale
                    || state.session_id != *session
                    || !(pcm && state.pcm_any_pad || state.selected_pad == Some(pad))
                    || state.sample(pad).is_none_or(|v| v.id != *sample)
                {
                    return reply(&mut stream, 409, r#"{"error":"sample_changed"}"#, allowed);
                }
                if let Some(bytes) = detail.pcm {
                    response(
                        &mut stream,
                        200,
                        &bytes,
                        "application/octet-stream",
                        allowed,
                    )
                } else {
                    reply(&mut stream, 200, &serde_json::to_string(&detail)?, allowed)
                }
            }
            _ => reply(
                &mut stream,
                409,
                r#"{"error":"window_unavailable"}"#,
                allowed,
            ),
        };
    }
    #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
    if first[0] == "GET"
        && let Some(path) = first[1].strip_prefix("/api/pad-activity/")
        && let Some((session, bank)) = path.split_once('/')
        && let Ok(bank) = bank.parse::<usize>()
        && bank < crate::pad_activity::BANKS
        && crate::pad_audio::ready()
        && store
            .lock()
            .map_err(|_| io::Error::other("snapshot poisoned"))?
            .matches_master_audio(session)
    {
        let levels = crate::pad_audio::activity(bank);
        return reply(&mut stream, 200, &serde_json::to_string(&levels)?, allowed);
    }
    #[cfg(all(feature = "firmware-1-4", target_os = "linux", target_arch = "aarch64"))]
    if let Some(session) = first[1].strip_prefix("/api/sequence-clock/") {
        let valid = store
            .lock()
            .map_err(|_| io::Error::other("snapshot poisoned"))?
            .matches_master_audio(session);
        if !valid {
            return reply(
                &mut stream,
                404,
                r#"{"error":"sequence_clock_unavailable"}"#,
                allowed,
            );
        }
        let Some(position) = crate::sequence_clock::read() else {
            return reply(&mut stream, 204, "", allowed);
        };
        return reply(
            &mut stream,
            200,
            &serde_json::to_string(&position)?,
            allowed,
        );
    }
    #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
    if let Some(session) = first[1].strip_prefix("/api/master-spectrum/") {
        let valid = store
            .lock()
            .map_err(|_| io::Error::other("snapshot poisoned"))?
            .matches_master_audio(session);
        if !valid {
            return reply(
                &mut stream,
                404,
                r#"{"error":"master_spectrum_unavailable"}"#,
                allowed,
            );
        }
        return match crate::master::take_spectrum() {
            Some(pcm) => response(&mut stream, 200, &pcm, "application/octet-stream", allowed),
            None => reply(&mut stream, 204, "", allowed),
        };
    }
    match first[1] {
        "/api/state" => {
            let snapshot = store
                .lock()
                .map_err(|_| io::Error::other("snapshot poisoned"))?
                .read();
            reply(
                &mut stream,
                200,
                &serde_json::to_string(&snapshot)?,
                allowed,
            )
        }
        #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
        "/api/audio-timing" => reply(
            &mut stream,
            200,
            &crate::pad_audio::timing().to_string(),
            allowed,
        ),
        #[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
        "/api/audio-timing/wav" if origin.is_none() => {
            if let Some(wav) = crate::pad_audio::trace_wav() {
                response(&mut stream, 200, &wav, "audio/wav", None)
            } else {
                reply(&mut stream, 404, r#"{"error":"No trace"}"#, None)
            }
        }
        "/api/health" => {
            let state = store
                .lock()
                .map_err(|_| io::Error::other("snapshot poisoned"))?
                .read();
            reply(&mut stream, 200, &serde_json::json!({"ok":true,"apiVersion":1,"readOnly":state.read_only,"saveSupported":state.save_supported}).to_string(), allowed)
        }
        path if path.starts_with("/api/commands/") => {
            let result = store
                .lock()
                .map_err(|_| io::Error::other("snapshot poisoned"))?
                .writer
                .result(&path[14..]);
            match result {
                Some(result) => reply(&mut stream, 200, &serde_json::to_string(&result)?, allowed),
                None => reply(
                    &mut stream,
                    404,
                    r#"{"error":"command_not_found"}"#,
                    allowed,
                ),
            }
        }
        path => static_file(&mut stream, path, allowed),
    }
}

fn allowed_origin(origin: &str, stream: &TcpStream) -> bool {
    let local = stream.local_addr().ok();
    local.is_some_and(|address| {
        origin == format!("http://{address}") || origin == format!("http://{}", address.ip())
    }) || matches!(
        origin,
        "http://localhost:8081"
            | "http://127.0.0.1:8081"
            | "http://localhost:8788"
            | "http://127.0.0.1:8788"
    )
}

fn reply(stream: &mut TcpStream, code: u16, body: &str, origin: Option<&str>) -> io::Result<()> {
    response(stream, code, body.as_bytes(), "application/json", origin)
}

fn static_file(stream: &mut TcpStream, path: &str, origin: Option<&str>) -> io::Result<()> {
    let root =
        std::path::PathBuf::from(std::env::var_os("MPC_CHOP_WEB_ROOT").unwrap_or_else(|| {
            if cfg!(feature = "sd-fx-pilot") {
                "/media/MPCMOD/ChopFX/www".into()
            } else {
                "/run/mpc-chop/www".into()
            }
        }));
    let path = if path == "/" { "/index.html" } else { path };
    if path.starts_with("/api/")
        || !path
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || b"/_.-".contains(&b))
        || path
            .split('/')
            .any(|part| part == ".." || part.starts_with('.'))
    {
        return reply(stream, 404, r#"{"error":"not_found"}"#, origin);
    }
    let file = root.join(path.trim_start_matches('/'));
    let safe = root
        .canonicalize()
        .ok()
        .zip(file.canonicalize().ok())
        .is_some_and(|(root, file)| file.starts_with(root));
    if !safe
        || file
            .metadata()
            .map_or(true, |m| !m.is_file() || m.len() > 4 * 1024 * 1024)
    {
        return reply(stream, 404, r#"{"error":"not_found"}"#, origin);
    }
    let body = std::fs::read(&file)?;
    let mime = match file.extension().and_then(|v| v.to_str()) {
        Some("html") => "text/html; charset=utf-8",
        Some("js") => "text/javascript",
        Some("json") => "application/json",
        Some("webmanifest") => "application/manifest+json",
        Some("css") => "text/css",
        Some("svg") => "image/svg+xml",
        Some("png") => "image/png",
        Some("ico") => "image/x-icon",
        _ => "application/octet-stream",
    };
    response(stream, 200, &body, mime, origin)
}

fn response(
    stream: &mut TcpStream,
    code: u16,
    body: &[u8],
    mime: &str,
    origin: Option<&str>,
) -> io::Result<()> {
    let cors = origin.map_or(String::new(), |v| {
        format!("Access-Control-Allow-Origin: {v}\r\nVary: Origin\r\n")
    });
    write!(
        stream,
        "HTTP/1.1 {code} {}\r\nContent-Type: {mime}\r\nContent-Length: {}\r\nConnection: close\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nAccess-Control-Allow-Methods: GET, POST, OPTIONS\r\nAccess-Control-Allow-Headers: Content-Type\r\n{cors}\r\n",
        match code {
            200 => "OK",
            202 => "Accepted",
            204 => "No Content",
            400 => "Bad Request",
            403 => "Forbidden",
            404 => "Not Found",
            405 => "Method Not Allowed",
            409 => "Conflict",
            503 => "Service Unavailable",
            _ => "Request Header Fields Too Large",
        },
        body.len()
    )?;
    stream.write_all(body)
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn binding_on_lan_or_all_interfaces_is_refused() {
        for address in ["0.0.0.0:0", "192.168.1.10:0", "[::]:0"] {
            assert_eq!(
                serve(crate::model::Store::new("test"), address.parse().unwrap())
                    .unwrap_err()
                    .kind(),
                io::ErrorKind::PermissionDenied
            );
        }
    }
}
