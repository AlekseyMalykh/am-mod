"""Apply the pinned bridge's AM backend changes once. No device operations."""
from pathlib import Path
R=Path(__file__).resolve().parents[1];B=R/'mpc-mix-bridge';S=B/'vendor/mpc-sample-sdk/src'
def edit(p,old,new):
 t=p.read_text();assert t.count(old)==1,(p,old[:80],t.count(old));p.write_text(t.replace(old,new))
edit(B/'bridge/Cargo.toml','firmware = [','am-mod = ["sd-chop-editor", "mpc-sample-sdk/am-mod"]\nfirmware = [')
edit(S.parent/'Cargo.toml','[features]','[features]\nam-mod = []')
edit(B/'bridge/src/lib.rs','pub mod amp_env;','#[cfg(all(feature="am-mod", target_os="linux", target_arch="aarch64"))]\nmod am_mod;\npub mod amp_env;')
edit(B/'bridge/src/firmware.rs','struct Chop {','pub(crate) struct Chop {')
edit(B/'bridge/src/firmware.rs','mpc_sample_sdk::export_mod!(Chop);','#[cfg(not(feature="am-mod"))]\nmpc_sample_sdk::export_mod!(Chop);')
old='''        // Never block app startup waiting for USB, and never fall back to 0.0.0.0.
        std::thread::spawn(move || {'''
edit(B/'bridge/src/firmware.rs',old,'''        #[cfg(feature="am-mod")]
        crate::am_mod::start_server(store.clone());
        #[cfg(not(feature="am-mod"))]
        // Never block app startup waiting for USB, and never fall back to 0.0.0.0.
        std::thread::spawn(move || {''')
edit(B/'bridge/src/server.rs','''    let listener = TcpListener::bind(address)?;
    eprintln!''','''    let listener = TcpListener::bind(address)?;
    serve_listener(store, listener)
}

pub fn serve_listener(store: Shared, listener: TcpListener) -> io::Result<()> {
    let address=listener.local_addr()?;
    if !matches!(address.ip(), IpAddr::V4(ip) if ip==Ipv4Addr::LOCALHOST || ip==Ipv4Addr::new(192,168,155,1)) {
        return Err(io::Error::other("invalid passed listener address"));
    }
    eprintln!''')
edit(B/'bridge/src/server.rs','''        std::thread::spawn(move || {
            if let Err(error) = connection(stream, store) {''','''        let counted=clients.clone();
        if std::thread::Builder::new().name("mpcmix-client".into()).spawn(move || {
            #[cfg(all(feature="am-mod", target_os="linux", target_arch="aarch64"))]
            let _connection=crate::am_mod::ClientGuard::new();
            if let Err(error) = connection(stream, store) {''')
edit(B/'bridge/src/server.rs','''            clients.fetch_sub(1, Ordering::Release);
        });''','''            clients.fetch_sub(1, Ordering::Release);
        }).is_err() { counted.fetch_sub(1, Ordering::Release); }
''')
# The host owns all firmware patches. Registration publishes callbacks only.
with (S/'loader.rs').open('a') as f:f.write('''
/// AM owns the verified image and calls UI/audio callbacks itself. Never patch sites here.
#[cfg(feature="am-mod")]
pub unsafe fn install_external(base:usize,module:&'static mut dyn Mod)->Result<(),InstallError>{
    if base==0 || MODULE.get().is_some(){return Err(InstallError::WrongFirmware);}
    unsafe{image::set_base(base)};
    let _=AUDIO.set(module.audio());let _=INPUT.set(module.input());
    module.on_start();
    MODULE.set(std::sync::Mutex::new(module)).map_err(|_|InstallError::NoHooks)
}
''')
edit(S/'sites.rs','fn dispatch_paint(component:', 'pub fn dispatch_paint(component:')
# No exported ALSA interposers in AM mode. Queries resolve to the host-owned native ALSA handle.
p=S/'audio.rs';t=p.read_text();t=t.replace('#[unsafe(no_mangle)]','#[cfg_attr(not(feature="am-mod"), unsafe(no_mangle))]');p.write_text(t)
edit(p,'fn look_up<T: Copy>(name: &core::ffi::CStr) -> Option<T> {','''fn look_up<T: Copy>(name: &core::ffi::CStr) -> Option<T> {
    #[cfg(feature="am-mod")]
    { return am_host::lookup(name); }
    #[cfg(not(feature="am-mod"))]
    {''')
edit(p,'''    Some(unsafe { core::mem::transmute_copy::<*mut libc::c_void, T>(&address) })
}''','''    Some(unsafe { core::mem::transmute_copy::<*mut libc::c_void, T>(&address) })
    }
}

#[cfg(feature="am-mod")]
pub mod am_host {
    use std::sync::OnceLock;
    pub type Lookup=unsafe extern "C" fn(*const libc::c_char)->*mut libc::c_void;
    static LOOKUP:OnceLock<Lookup>=OnceLock::new();
    pub fn set(f:Lookup)->bool{LOOKUP.set(f).is_ok()}
    pub(super) fn lookup<T:Copy>(name:&core::ffi::CStr)->Option<T>{
        let address=unsafe{LOOKUP.get()?(name.as_ptr())};
        (!address.is_null()).then(||unsafe{core::mem::transmute_copy(&address)})
    }
}''')
# The existing capture wraps AM's route callback, not a second patch/trampoline.
edit(B/'bridge/src/pad_audio.rs','''    if !cfg!(feature = "sd-fx-pilot")''','''    if cfg!(feature="am-mod") && ORIGINAL.load(Acquire)==0 { return; }
    if !cfg!(feature = "sd-fx-pilot")''')
edit(B/'bridge/src/pad_audio.rs','''    if [0xd503233f, 0xa9bc7bfd, 0x52800000, 0x910003fd]''','''    if !cfg!(feature="am-mod") && [0xd503233f, 0xa9bc7bfd, 0x52800000, 0x910003fd]''')
edit(B/'bridge/src/pad_audio.rs','''    let result = (|| {
        let mut hook = HookEngine::new(fw)?;''','''    #[cfg(feature="am-mod")]
    { READY.store(true,Release); }
    #[cfg(not(feature="am-mod"))]
    { let result = (|| {
        let mut hook = HookEngine::new(fw)?;''')
edit(B/'bridge/src/pad_audio.rs','''    eprintln!("Chop pad audio: {result:?}");
}''','''    eprintln!("Chop pad audio: {result:?}"); }
}

#[cfg(feature="am-mod")]
pub fn set_host_mix(callback:usize){ORIGINAL.store(callback,Release);}
#[cfg(feature="am-mod")]
pub unsafe fn host_capture(pad:usize,src:usize,dst:usize,params:usize,n:i32)->i32{
    unsafe{capture(pad,src,dst,params,n)}
}''')
print('Applied AM integration backend; no SDK hooks or ALSA exports in am-mod profile')
