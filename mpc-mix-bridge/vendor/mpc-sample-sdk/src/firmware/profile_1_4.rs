//! Runtime entry points of the exact 1.4.0.8 stock executable.
//! Hook and call prologues are pinned to this build.

use crate::firmware::{Entry, Purpose};

pub(crate) const BUILD_ID_NOTE: [u8; 36] = [
    0x04, 0x00, 0x00, 0x00, 0x14, 0x00, 0x00, 0x00, 0x03, 0x00, 0x00, 0x00, 0x47, 0x4e, 0x55, 0x00,
    0x1b, 0x51, 0x36, 0x78, 0x82, 0x44, 0x5e, 0xaa, 0xed, 0xc1, 0x54, 0xaa, 0x43, 0xff, 0x25, 0xca,
    0xf3, 0xb9, 0xbd, 0x91,
];
pub(crate) const PAINT_ORIGINAL: usize = 0x0117_49e0;

pub(crate) const fn relocate(legacy: usize) -> Option<(usize, Option<u32>)> {
    match legacy {
        0x023a_ff60 => Some((0x0283e610, Some(0xd503233f))), // SURFACE
        0x0159_f230 => Some((0x01c34360, Some(0x39402003))), // CC
        0x0159_f2f0 => Some((0x01c34420, Some(0xd503245f))), // BUTTONS
        0x0114_9880 => Some((0x011db5a0, Some(0xd503233f))), // REPAINT
        0x0196_8020 => Some((0x021f1fc0, Some(0xd503233f))), // CONTROL
        0x01df_3330 => Some((0x01e7f040, Some(0xd503233f))), // SAMPLE_SERVICE_CTOR
        0x01df_6d40 => Some((0x01e82cb0, Some(0xd503233f))), // SAMPLE_SERVICE_DTOR
        0x01df_6ed0 => Some((0x01e82e40, Some(0xd503233f))), // SAMPLE_SERVICE_DELETE
        0x6e2_12a0 => Some((0x076f6170, None)),              // SAMPLE_PAGE_VTABLE
        0x6e1_faa0 => Some((0x076f4998, None)),              // PROJECT_SAVE_SCREEN_VTABLE
        0x112_fd50 => Some((0x011c1890, Some(0xd503233f))),  // CHOP_PREDICATE
        0x102_d5e0 => Some((0x010bea80, Some(0xd503233f))),  // SET_COLOUR
        0x102_e000 => Some((0x010bf4a0, Some(0xd503233f))),  // FILL_RECT
        0x102_dca0 => Some((0x010bf140, Some(0xd503233f))),  // SET_FONT
        0x108_17b0 => Some((0x01112cb0, Some(0xd503233f))),  // DRAW_TEXT
        0x108_2810 => Some((0x01113d10, Some(0xd503233f))),  // FONT
        0x107_0d60 => Some((0x01102260, Some(0xd503245f))),  // FONT_DROP
        0x00f5_35c0 => Some((0x00fe4b70, Some(0xd503233f))), // STRING_FROM_C
        0xf0_a290 => Some((0x00f9b720, Some(0xd503245f))),   // STRING_DROP
        0x295_0aa0 => Some((0x02c82d80, Some(0xd503233f))),  // SLICE_RESET
        0x295_0d20 => Some((0x02c83000, Some(0xd503233f))),  // SLICE_INSERT
        0x295_0bb0 => Some((0x02c82e90, Some(0xd503233f))),  // SLICE_SET_END
        0x0123_bca0 => Some((0x012d0370, Some(0xd503233f))), // RELEASE_SHARED
        0x166_80a0 => Some((0x01cddf70, Some(0xd503233f))),  // SELECT_SLICE
        0x15d_2840 => Some((0x01c552d0, Some(0xd503233f))),  // SET_CHOP_MODE
        0x0143_ed40 => Some((0x01a44220, Some(0xd503233f))), // EXTRACT_CTOR
        0x0143_f0b0 => Some((0x01a44590, Some(0xd503233f))), // EXTRACT_EXEC
        0x01d8_aff0 => Some((0x01e61820, Some(0xd503233f))), // WRITER
        0x0165_80d0 => Some((0x01ccadb0, Some(0xd503233f))), // EXTRACT_HANDLER
        0x01df_4ac0 => Some((0x01e807d0, Some(0xd503233f))), // BUILD_SAMPLE
        0x286_dd00 => Some((0x02d7cbe0, Some(0xd503233f))),  // FREE_PAD
        0x280_47b0 => Some((0x02d16c10, Some(0xd503233f))),  // PAD_BUSY
        _ => None,
    }
}

const fn guard(offset: usize, word: u32) -> Entry {
    Entry {
        offset,
        purpose: Purpose::Probe,
        word: Some(word),
    }
}

pub(crate) const GUARDS: [Entry; 69] = [
    guard(0x0283e614, 0xa9bd7bfd),
    guard(0x0283e618, 0x910003fd),
    guard(0x0283e61c, 0xa90153f3),
    guard(0x01c34364, 0x12001822),
    guard(0x01c34368, 0xf9400000),
    guard(0x01c3436c, 0x1e220040),
    guard(0x01c34424, 0x39402401),
    guard(0x01c34428, 0x39402002),
    guard(0x01c3442c, 0x7100003f),
    guard(0x011db5a4, 0xd101c3ff),
    guard(0x011db5a8, 0xa9047bfd),
    guard(0x011db5ac, 0x910103fd),
    guard(0x021f1fc4, 0xa9bc7bfd),
    guard(0x021f1fc8, 0x0f000401),
    guard(0x021f1fcc, 0x910003fd),
    guard(0x01e7f044, 0xd10143ff),
    guard(0x01e7f048, 0xa9017bfd),
    guard(0x01e7f04c, 0x910043fd),
    guard(0x01e82cb4, 0x9002dca1),
    guard(0x01e82cb8, 0xf9451c21),
    guard(0x01e82cbc, 0xa9be7bfd),
    guard(0x01e82e44, 0x9002dca1),
    guard(0x01e82e48, 0xf9451c21),
    guard(0x01e82e4c, 0xa9be7bfd),
    guard(0x011c1894, 0xa9be7bfd),
    guard(0x011c1898, 0x910003fd),
    guard(0x011c189c, 0xf9000bf3),
    guard(0x010bea84, 0xd10183ff),
    guard(0x010bea88, 0xa9047bfd),
    guard(0x010bea8c, 0x910103fd),
    guard(0x010bf4a4, 0xd100c3ff),
    guard(0x010bf4a8, 0xb0034aa5),
    guard(0x010bf4ac, 0xf94128a5),
    guard(0x010bf144, 0xa9be7bfd),
    guard(0x010bf148, 0x910003fd),
    guard(0x010bf14c, 0xa90153f3),
    guard(0x01112cb4, 0xd10283ff),
    guard(0x01112cb8, 0xa9067bfd),
    guard(0x01112cbc, 0x910183fd),
    guard(0x01113d14, 0xd102c3ff),
    guard(0x01113d18, 0xb0034802),
    guard(0x01113d1c, 0xf9412842),
    guard(0x01102264, 0xf9400000),
    guard(0x01102268, 0xb4000140),
    guard(0x0110226c, 0x91002001),
    guard(0x00fe4b74, 0xa9be7bfd),
    guard(0x00fe4b78, 0x910003fd),
    guard(0x00fe4b7c, 0xa90153f3),
    guard(0x00f9b724, 0xf9400000),
    guard(0x00f9b728, 0xd1004000),
    guard(0x00f9b72c, 0x88dffc01),
    guard(0x02c82d84, 0xd10103ff),
    guard(0x02c82d88, 0xa9017bfd),
    guard(0x02c82d8c, 0x910043fd),
    guard(0x02c83004, 0xa9ba7bfd),
    guard(0x02c83008, 0x2a0303e5),
    guard(0x02c8300c, 0x910003fd),
    guard(0x02c82e94, 0xd10143ff),
    guard(0x02c82e98, 0xa9017bfd),
    guard(0x02c82e9c, 0x910043fd),
    guard(0x012d0374, 0xa9be7bfd),
    guard(0x012d0378, 0x91002001),
    guard(0x012d037c, 0x910003fd),
    guard(0x01cddf74, 0xd10483ff),
    guard(0x01cddf78, 0xa90d7bfd),
    guard(0x01cddf7c, 0x910343fd),
    guard(0x01c552d4, 0xd101c3ff),
    guard(0x01c552d8, 0xf002ede2),
    guard(0x01c552dc, 0xf9412842),
];
