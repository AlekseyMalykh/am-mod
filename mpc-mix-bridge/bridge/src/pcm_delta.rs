// Each channel predicts from its previous sample. Blocks decode independently.
pub(crate) fn encode(samples: impl Iterator<Item = i16>, out: &mut Vec<u8>) {
    let mut previous = [0i16; 2];
    for (i, sample) in samples.enumerate() {
        let p = &mut previous[i % 2];
        let delta = sample.wrapping_sub(*p);
        *p = sample;
        let mut code = ((delta as u16) << 1) ^ ((delta >> 15) as u16);
        while code >= 128 {
            out.push((code as u8 & 127) | 128);
            code >>= 7;
        }
        out.push(code as u8);
    }
}

pub(crate) fn decode(bytes: &[u8], pcm: &mut [u8]) -> bool {
    let mut previous = [0i16; 2];
    let mut input = bytes.iter().copied();
    for (i, out) in pcm.chunks_exact_mut(2).enumerate() {
        let mut code = 0u16;
        let mut done = false;
        for shift in [0, 7, 14] {
            let Some(byte) = input.next() else {
                return false;
            };
            if shift == 14 && byte > 3 {
                return false;
            }
            code |= u16::from(byte & 127) << shift;
            if byte < 128 {
                done = true;
                break;
            }
        }
        if !done {
            return false;
        }
        let delta = (code >> 1) as i16 ^ -(code as i16 & 1);
        let p = &mut previous[i % 2];
        *p = p.wrapping_add(delta);
        out.copy_from_slice(&p.to_le_bytes());
    }
    input.next().is_none()
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn stereo_wrap_and_large_deltas_round_trip() {
        let source = [
            31, -32, 63, 66, 32767, -32768, -32768, 32767, 55, 55, -256, -22000,
        ];
        let mut bytes = vec![];
        encode(source.into_iter(), &mut bytes);
        let mut pcm = [0; 24];
        assert!(decode(&bytes, &mut pcm));
        assert_eq!(
            source
                .into_iter()
                .flat_map(i16::to_le_bytes)
                .collect::<Vec<_>>(),
            pcm
        );
        assert!(!decode(&bytes[..bytes.len() - 1], &mut pcm));
        assert!(!decode(&[0xff, 0xff, 0x7f], &mut pcm));
    }
}
