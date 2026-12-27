//! The iPhone 3G's (n82ap) 1 MiB NOR for its IMG3 firmwares (iPhone OS 2.0 to 4.2.1): the later 8900 layout n72nor
//! builds (the superblock at 0, SysCfg at 0x4000, the all_flash img3s packed from 0x8000 with every SHSH wrapped
//! under the emulated UID — the same bytes the S5L8720's engine UID uses, and the S5L8900's too, devos50's
//! 0123456789ABCDEF x2), with the nvram bank the 8900 boot reads: n45nor's boot-args (the kernel's serial console,
//! root on the volume's first partition) and the identity's Wi-Fi and Bluetooth MACs.
//!
//! No image is decrypted or modified — the all_flash img3s go in as Apple ships them, still GID-encrypted with
//! their own certificates, so the unpublished LLB key is never needed. The machine enters iBoot itself (the boot's
//! `iboot=`), so the chain never runs the NOR's own LLB; iBoot reads the DeviceTree and its logos out of this NOR.
//!
//! ```ignore
//! let nor = n82nor::build(&identity, &images, &types)?;   // the all_flash img3s by type, the stock order first
//! ```
use crate::error::Result;
use crate::n45nor::BOOT_ARGS;
use crate::n72nor;
use crate::n72nor::Identity;
use std::collections::BTreeMap;

/// n72nor's layout with the 8900 boot's own nvram variables in its bank.
pub fn build(id: &(impl Identity + ?Sized), images: &BTreeMap<String, Vec<u8>>, types: &[String]) -> Result<Vec<u8>> {
    let mut nor = n72nor::build(id, images, types, None)?; // packs from 0x8000, wraps every image's SHSH
    // debug-uarts: iBoot prints to the serial console with it (without it a 2.x boot is silent, and a first-boot
    // failure leaves nothing to read); then the 8900 boot's own variables: the kernel's boot-args and the MACs.
    let mut common = vec![
        ("debug-uarts".to_string(), "1".to_string()),
        ("boot-args".to_string(), BOOT_ARGS.to_string()),
    ];
    for (var, key) in [("wifiaddr", "wifi-mac"), ("btaddr", "bt-mac")] {
        if let Some(v) = id.field(key) {
            common.push((var.into(), v.to_uppercase()));
        }
    }
    nor[n72nor::NVRAM..n72nor::NVRAM + n72nor::NVRAM_BANK].copy_from_slice(&n72nor::nvram_bank(&common)?);
    Ok(nor)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A minimal img3: header, a DATA tag, an SHSH tag of 16 bytes (n72nor::build wraps it under the UID key).
    fn img3(kind: &str) -> Vec<u8> {
        let mut tags = Vec::new();
        for (tag, len) in [(b"ATAD", 8usize), (b"HSHS", 16)] {
            tags.extend_from_slice(tag);
            tags.extend_from_slice(&((12 + len) as u32).to_le_bytes());
            tags.extend_from_slice(&(len as u32).to_le_bytes());
            tags.extend(std::iter::repeat_n(7u8, len));
        }
        let mut d = vec![0x33, 0x67, 0x6D, 0x49];
        d.extend_from_slice(&((0x14 + tags.len()) as u32).to_le_bytes());
        d.extend_from_slice(&(tags.len() as u32).to_le_bytes());
        d.extend_from_slice(&[0; 4]);
        d.extend(kind.as_bytes().iter().rev());
        d.extend_from_slice(&tags);
        d
    }

    /// The 8900's nvram carries the boot-args first, then the identity's MACs; the packed image's SHSH is wrapped.
    #[test]
    fn nor_carries_the_8900_boot_args() {
        let id: &[(&str, &str)] = &[("model-number", "MB046"), ("wifi-mac", "02:1a:2b:3c:4d:5e")];
        let images: BTreeMap<String, Vec<u8>> =
            [("dtre", img3("dtre"))].into_iter().map(|(k, v)| (k.to_string(), v)).collect();
        let types = vec!["dtre".to_string()];
        let nor = build(id, &images, &types).unwrap();
        assert_eq!(nor.len(), n72nor::SIZE);
        let text = String::from_utf8_lossy(&nor[n72nor::NVRAM + 0x30..n72nor::NVRAM + 0x830]).into_owned();
        assert!(text.contains("debug-uarts=1\0"), "{text}"); // iBoot's serial console switch
        assert!(text.contains(&format!("boot-args={BOOT_ARGS}\0")), "{text}");
        assert!(text.contains("\0wifiaddr=02:1A:2B:3C:4D:5E\0"), "{text}");
        assert!(!text.contains("btaddr"), "{text}");
        // the packed image at 0x8000: its type intact, its SHSH wrapped under the UID key (not the plain bytes)
        let packed = &nor[0x8000..0x8080];
        assert_eq!(n72nor::img3_type(packed).unwrap(), "dtre");
        assert_eq!(n72nor::le32(packed, 4), 0x80); // fullSize rewritten to the 0x40-padded length
        let shsh = &packed[0x14 + 20 + 12..0x14 + 20 + 28];
        assert_ne!(shsh.to_vec(), vec![7u8; 16]); // wrapped, so no longer the filler
        assert_eq!(shsh, wrapped_filler().as_slice(), "the SHSH is the UID-wrapped filler");
    }

    /// The 16-byte filler encrypted under n72nor's wrapping key (CBC, zero IV): what wrap_shsh leaves in the SHSH.
    fn wrapped_filler() -> [u8; 16] {
        use aes::cipher::{BlockEncryptMut, KeyIvInit, block_padding::NoPadding};
        let key: [u8; 16] = n72nor::wrapping_key();
        let mut out = [7u8; 16].to_vec();
        let len = out.len();
        let c = cbc::Encryptor::<aes::Aes128>::new((&key).into(), &[0u8; 16].into());
        c.encrypt_padded_mut::<NoPadding>(&mut out, len).unwrap();
        let mut b = [0u8; 16];
        b.copy_from_slice(&out);
        b
    }
}
