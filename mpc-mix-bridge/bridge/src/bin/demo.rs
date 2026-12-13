use mpc_chop_bridge::{
    model::{BINS, Pad, Sample, Slice, Store},
    server,
};
use std::time::Duration;

fn main() -> std::io::Result<()> {
    let store = Store::new("demo");
    let update = store.clone();
    std::thread::spawn(move || {
        loop {
            let pads = (0..16)
                .map(|index| {
                    let frames = 176_400 + u32::from(index) * 11_025;
                    let peaks = (0..BINS)
                        .map(|i| {
                            let t = i as f32 / BINS as f32;
                            let pulse = (-(t * 8.0).fract() * 12.0).exp();
                            let wave = (t * (70.0 + f32::from(index)) * std::f32::consts::TAU)
                                .sin()
                                .abs();
                            let value = (pulse * (0.35 + 0.6 * wave)).min(0.95);
                            [-value * 0.85, value]
                        })
                        .collect();
                    Pad {
                        index,
                        sample: Some(Sample {
                            sample_points: None,
                            amp_env: None,
                            id: format!("demo-pad-{index}"),
                            name: format!("SYNTHETIC BREAK {:02}", index + 1),
                            frames,
                            channels: 2,
                            sample_rate: 44_100,
                            trim: Some(Slice {
                                start: 0,
                                end: frames,
                            }),
                            slices: (0..8)
                                .map(|i| Slice {
                                    start: frames * i / 8,
                                    end: frames * (i + 1) / 8,
                                })
                                .collect(),
                            peaks,
                            waveform_status: "ready".into(),
                        }),
                    }
                })
                .collect();
            if let Ok(mut store) = update.lock() {
                store.publish(pads, Some(0), "Synthetic demo · no MPC connected", false);
            }
            std::thread::sleep(Duration::from_millis(500));
        }
    });
    server::serve(
        store,
        "127.0.0.1:8787".parse().expect("static socket address"),
    )
}
