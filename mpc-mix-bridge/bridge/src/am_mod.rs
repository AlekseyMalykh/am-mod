//! Explicit AM-owned backend. No constructors, firmware patches or ALSA exports.
use crate::{firmware::Chop, model::Shared};
use std::{
    net::TcpListener,
    os::{
        fd::{AsRawFd, FromRawFd},
        unix::net::UnixStream,
    },
    sync::atomic::{AtomicU32, Ordering::*},
    time::Duration,
};
static STATUS: AtomicU32 = AtomicU32::new(0);
static CLIENTS: AtomicU32 = AtomicU32::new(0);
static STORE: std::sync::OnceLock<Shared> = std::sync::OnceLock::new();
static INVALIDATED: std::sync::atomic::AtomicBool = std::sync::atomic::AtomicBool::new(false);
#[repr(C)]
pub struct Host {
    pub abi: u32,
    pub size: u32,
    pub image: usize,
    pub mix: usize,
    pub lookup: mpc_sample_sdk::audio::am_host::Lookup,
}
pub struct ClientGuard;
impl ClientGuard {
    pub fn new() -> Self {
        CLIENTS.fetch_add(1, AcqRel);
        Self
    }
}
impl Drop for ClientGuard {
    fn drop(&mut self) {
        CLIENTS.fetch_sub(1, AcqRel);
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn am_mix_bridge_status() -> u32 {
    if CLIENTS.load(Acquire) > 0 {
        3
    } else {
        STATUS.load(Acquire)
    }
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn am_mix_bridge_start(host: *const Host) -> i32 {
    if host.is_null() {
        return 0;
    }
    let h = unsafe { &*host };
    if h.abi != 1
        || h.size as usize != size_of::<Host>()
        || h.image == 0
        || h.mix == 0
        || STATUS.compare_exchange(0, 1, AcqRel, Acquire).is_err()
    {
        return 0;
    }
    if !mpc_sample_sdk::audio::am_host::set(h.lookup) {
        STATUS.store(4, Release);
        return 0;
    }
    crate::pad_audio::set_host_mix(h.mix);
    let module = Box::leak(Box::new(Chop::default()));
    if unsafe { mpc_sample_sdk::loader::install_external(h.image, module) }.is_err() {
        STATUS.store(4, Release);
        return 0;
    }
    if !crate::pad_audio::ready() {
        STATUS.store(4, Release);
        return 0;
    }
    1
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn am_mix_bridge_sum(
    pad: usize,
    src: usize,
    dst: usize,
    params: usize,
    n: i32,
) -> i32 {
    unsafe { crate::pad_audio::host_capture(pad, src, dst, params, n) }
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn am_mix_bridge_write(pcm: usize, buffer: *const i32, n: u64) -> i64 {
    unsafe { mpc_sample_sdk::audio::snd_pcm_writei(pcm, buffer, n) }
}
#[unsafe(no_mangle)]
pub unsafe extern "C" fn am_mix_bridge_paint(component: usize, graphics: usize) {
    if INVALIDATED.load(Acquire) {
        let Some(store) = STORE.get() else { return };
        let Ok(mut state) = store.try_lock() else {
            return;
        };
        state.invalidate_session();
        drop(state);
        if mpc_sample_sdk::loader::with_mod(|module| module.on_host_reset()).is_none() {
            return;
        }
        INVALIDATED.store(false, Release);
    }
    if mpc_sample_sdk::platform::page::is_sample_page(component) {
        unsafe { mpc_sample_sdk::dispatch_external_paint(component, graphics) };
    }
}
#[unsafe(no_mangle)]
pub extern "C" fn am_mix_bridge_volume(value: u32) {
    crate::pad_audio::master(value);
}

#[unsafe(no_mangle)]
pub extern "C" fn am_mix_bridge_invalidate() {
    INVALIDATED.store(true, Release);
    for pad in 0..crate::PAD_COUNT {
        crate::pad_audio::identify(pad, 0, 0);
    }
    if let Some(store) = STORE.get() {
        // Called by AM's UI project owner. Never waits for a network operation.
        if let Ok(mut state) = store.try_lock() {
            state.invalidate_session();
        }
    }
}

fn listener() -> std::io::Result<TcpListener> {
    let channel = UnixStream::connect("/run/mpc-trial-app/mpc-mix.sock")?;
    let mut tag = [0u8; 1];
    let mut io = libc::iovec {
        iov_base: tag.as_mut_ptr().cast(),
        iov_len: 1,
    };
    let mut control = [0usize; 8];
    let mut msg: libc::msghdr = unsafe { std::mem::zeroed() };
    msg.msg_iov = &mut io;
    msg.msg_iovlen = 1;
    msg.msg_control = control.as_mut_ptr().cast();
    msg.msg_controllen = size_of_val(&control);
    let result = unsafe { libc::recvmsg(channel.as_raw_fd(), &mut msg, libc::MSG_CMSG_CLOEXEC) };
    if result != 1 || tag[0] != b'M' || msg.msg_flags & libc::MSG_CTRUNC != 0 {
        return Err(std::io::Error::other("bad listener message"));
    }
    let c = unsafe { libc::CMSG_FIRSTHDR(&msg) };
    if c.is_null() {
        return Err(std::io::Error::other("missing listener"));
    }
    let header = unsafe { &*c };
    if header.cmsg_level != libc::SOL_SOCKET
        || header.cmsg_type != libc::SCM_RIGHTS
        || header.cmsg_len != unsafe { libc::CMSG_LEN(size_of::<i32>() as u32) } as usize
    {
        return Err(std::io::Error::other("bad listener control"));
    }
    let fd = unsafe { *(libc::CMSG_DATA(c) as *const i32) };
    if fd < 0 {
        return Err(std::io::Error::other("bad listener fd"));
    }
    let listener = unsafe { TcpListener::from_raw_fd(fd) };
    let address = listener.local_addr()?;
    if address.ip() != std::net::Ipv4Addr::new(192, 168, 155, 1) || address.port() != 8787 {
        return Err(std::io::Error::other("wrong listener address"));
    }
    Ok(listener)
}
pub fn start_server(store: Shared) {
    let _ = STORE.set(store.clone());
    if std::thread::Builder::new()
        .name("mpcmix-listener".into())
        .spawn(move || {
            let mut last_error = String::new();
            loop {
                match listener() {
                    Ok(listener) => {
                        eprintln!("MPC_MIX HOST_LISTENER_READY");
                        STATUS.store(2, Release);
                        if let Err(error) = crate::server::serve_listener(store.clone(), listener) {
                            eprintln!("MPC Mix listener: {error}");
                            STATUS.store(4, Release);
                        } else {
                            return;
                        }
                    }
                    Err(error) => {
                        let message = error.to_string();
                        if message != last_error {
                            eprintln!("MPC_MIX WAIT_HOST_LISTENER: {message}");
                            last_error = message;
                        }
                        STATUS.store(1, Release);
                    }
                }
                std::thread::sleep(Duration::from_secs(1));
            }
        })
        .is_err()
    {
        STATUS.store(4, Release);
    }
}
