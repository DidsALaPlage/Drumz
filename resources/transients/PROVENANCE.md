# Transient sample provenance

The transient samples in this folder come from the **Versilian Community Sample
Library (VCSL)**, an open CC0 1.0 sample library by Versilian Studios LLC.

- Upstream repository: https://github.com/sgossner/VCSL
- Upstream commit: `7f9e4b50cf48d03092cbcb8091c77bc67cd81409`
- License: **Creative Commons Zero 1.0 Universal (CC0 1.0)** — see `LICENSE-CC0.txt`
- Upstream README license statement: https://github.com/sgossner/VCSL/blob/master/README.md

CC0 requires no attribution. This record is kept so the embedded sounds remain
easy to audit and reproduce.

## Source files and modifications

All output files are 44.1 kHz, 16-bit mono PCM WAVs. Each upstream stereo WAV was
mixed to mono, trimmed to the transient (leading silence removed, maximum lengths
between 0.20 s and 0.40 s), peak-normalised to −0.9 dBFS, and given a 0.5 ms
fade-in and 10 ms fade-out. The one 48 kHz source was linearly resampled to
44.1 kHz. No other processing was applied.

| Output file | Upstream path (under the VCSL repository) | Upstream SHA-256 |
|---|---|---|
| `transient_clap.wav` | `Idiophones/Struck Idiophones/Claps/Clap_rr1.wav` | `4c9f3fe4a34733b9be6ed9ce5e5aad48b19c1029ae9c6dd1b96294a847539e3f` |
| `transient_clave.wav` | `Idiophones/Struck Idiophones/Claves/Claves1_Hit_v1_rr1_Mid.wav` | `19379cc794b9e50d4dc55200238e27091bedab63b7370eb625490c7a96631b34` |
| `transient_wood.wav` | `Idiophones/Struck Idiophones/Woodblock/wood_click_mp.wav` | `00b76f9fe96c118f29dfc69866c12ec11f2e1264f6cb9c0b36912c2210b015fe` |
| `transient_slap.wav` | `Idiophones/Struck Idiophones/Slapstick/slapstick_rr2.wav` | `c1fef8439ef3e5c1db60c074255fc072807bde049026ef9e3b199deb75acc1e8` |
| `transient_anvil.wav` | `Idiophones/Struck Idiophones/Anvil/Anvil_Hit1_v1_rr1_Mid.wav` | `1fb23c5f9113a9ac8eea21c7fc59f4e3c8baa956c9b74052fef2630f52aeef9b` |
| `transient_brake.wav` | `Idiophones/Struck Idiophones/Brake Drum/BrakeDrum2_Hammer3_v1_rr1_Mid.wav` | `d646595c33c6dd3c843a097bcd1761a3acd09059aed211920adec0efd005a632` |
| `transient_shaker.wav` | `Idiophones/Struck Idiophones/Shaker, Small/Mid_Shaker_Slap_rr1.wav` | `793c21eb3afdcd68535b3b1df45a097625fc02f26fb7bc86f1dc5b1e5b28e8db` |
| `transient_tamb.wav` | `Idiophones/Struck Idiophones/Tambourine 1/Tamb1_Hit_v2_rr1_Mid.wav` | `885ebf1d70f8e888f576682e4e4112b92b69649162f392c83b3379c91a09cf41` |
| `transient_bongo.wav` | `Membranophones/Struck Membranophones/Bongos/BongoH_HitMuted1_v1_rr1_Mid.wav` | `64d46278b649476cbefcdf4ceec2618fcc500723348bfecb3620c8950e5d3753` |
| `transient_darbuka.wav` | `Membranophones/Struck Membranophones/Darbuka/Darbuka_3_hit_vl1_rr1.wav` | `bf17760d121507998b70b7ad49f77740ca981faf0821d7003771224690e0efcb` |
| `transient_guiro.wav` | `Idiophones/Struck Idiophones/Guiro/Guiro_Hit_rr1_Mid.wav` | `e7d4bf1c28521e3410d710688a576f2fe5f6c5339e754417ae3c1a46a386cf42` |
