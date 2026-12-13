#[cfg(all(feature="am-mod", target_os="linux", target_arch="aarch64"))]
mod am_mod;
pub mod amp_env;
pub mod model;
#[cfg(feature = "firmware-1-4")]
mod native_flatten;
pub mod server;
pub mod smpl;
pub mod wave;
pub mod write;

const PAD_COUNT: usize = 128;

#[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
mod firmware;

#[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
mod disk_wave;

#[cfg(any(
    test,
    all(feature = "firmware", target_os = "linux", target_arch = "aarch64")
))]
mod master;
#[cfg(any(
    test,
    all(feature = "firmware", target_os = "linux", target_arch = "aarch64")
))]
mod master_stream;
#[cfg(any(
    test,
    all(feature = "firmware", target_os = "linux", target_arch = "aarch64")
))]
mod pad_activity;
#[cfg(all(feature = "firmware", target_os = "linux", target_arch = "aarch64"))]
mod pad_audio;
#[cfg(any(test, all(feature = "firmware", target_os = "linux", target_arch = "aarch64")))]
mod mixer_solo;
#[cfg(any(
    test,
    all(feature = "firmware", target_os = "linux", target_arch = "aarch64")
))]
mod pcm_delta;
#[cfg(all(feature = "firmware-1-4", target_os = "linux", target_arch = "aarch64"))]
mod sequence_clock;

#[cfg(any(
    test,
    all(feature = "firmware", target_os = "linux", target_arch = "aarch64")
))]
mod pad_playout;
#[cfg(any(
    test,
    all(feature = "firmware", target_os = "linux", target_arch = "aarch64")
))]
mod returns;
