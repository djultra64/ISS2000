"""Keep PAL High graphics and take selected original Low audio branches.

Original project work: djultra64. All original sources and ROM bytes stay intact.
"""
import argparse
import hashlib
import json
from pathlib import Path

ROM_SHA256 = '6ce6739b8ead149857c9442178a1ecd9b7f6d15b93a582c7208ca85d493817bf'
TRAINING = '8004E298'
PROFILES = {
    # s0 already holds the masked sequence ID. Only 0x1D needs the Low path.
    TRAINING: dict(
        rom=0x4EE98, size=0x138, branch=0x8004E2F4, mnemonic='beq', target=0x8004E304,
        source_sha256='51f8e1004c58e99002258e0c8940a8c13199795d0899ab682641c6b4dc6c1b71',
        body_sha256='96fb167ffe5328ac0075c073a1ac2e0fb8ad81995112e87446450a1dfbcb86ca'),
    # Crowd command filtering and substitutions.
    '8004D814': dict(
        rom=0x4E414, size=0x548, branch=0x8004D8E4, mnemonic='beq', target=0x8004D938,
        source_sha256='6d95697672878eca7796c1a7ff9facd96a32af09ce795e05196130e3b571a431',
        body_sha256='602bd6185654bea1da1e7bc36ec6d044cd54593abc2f0c2480e6252f043655ab'),
    # Periodic crowd update only. The earlier 8004C350 commentary branch stays intact.
    '8004C244': dict(
        rom=0x4CE44, size=0x1E0, branch=0x8004C3B4, mnemonic='bne', target=0x8004C3CC,
        source_sha256='718ea808ba29b5c97d99083be4808d179456fefe56a784603789290a1d7d51b4',
        body_sha256='d5b588de45f9ac68b1bc2b1797ab7f612af87873897d25cff858262cbbb01264'),
    # Effect updates for 0x106/0x107 and secondary events for 0x106.
    '80052EE4': dict(
        rom=0x53AE4, size=0xD0, branch=0x80052F58, mnemonic='beq', target=0x80052F78,
        source_sha256='7a85abee5feef4719e1b84a82c4700d7fa8131f86e2ee5cc2ee905a54c0c256a',
        body_sha256='70e7cfeedb964d89449b6aa634d8220589844dd2bc2bd6977439692b5e909a20'),
    '800533F4': dict(
        rom=0x53FF4, size=0x27C, branch=0x80053448, mnemonic='bne', target=0x8005365C,
        source_sha256='7a927e978c90c60e594f8a4367a23c07fe337070f1e3983240a36ea3b25e2752',
        body_sha256='799fcdd7342eed68d956513eff5bc2d24facbab191efdb390201798d64542bfa'),
}


def replace_once(text: str, old: str, new: str) -> str:
    if text.count(old) != 1:
        raise ValueError(f'Expected exactly one PAL audio source match for {old!r}')
    return text.replace(old, new)


def derive(source: bytes, key: str) -> bytes:
    profile = PROFILES[key]
    if hashlib.sha256(source).hexdigest() != profile['source_sha256']:
        raise ValueError(f'Pinned PAL audio source digest mismatch at {key}')

    # Give the private C++ entry strong linkage on Windows without changing recomp.h.
    include = '#include "recomp.h"\n'
    text = replace_once(source.decode(), include, include +
                        '#ifdef _WIN32\n#undef RECOMP_FUNC\n'
                        '#define RECOMP_FUNC __declspec(noinline)\n#endif\n')
    text = replace_once(text, f'RECOMP_FUNC void func_{key}_resident(',
                        f'extern "C" RECOMP_FUNC void iss2000_pal_full_audio_{key}(')

    # Keep the 8004FE14 call, its real return value and both copies of the delay slot.
    mnemonic = profile['mnemonic']
    condition, low = {'beq': ('ctx->r2 == 0', 'true'), 'bne': ('ctx->r2 != 0', 'false')}[mnemonic]
    if key == TRAINING:
        low = 'ctx->r2 == 0 || ctx->r16 == 0X1D'
    anchor = (f"    // 0x{profile['branch']:08X}: {mnemonic}         $v0, $zero, "
              f"L_{profile['target']:08X}\n")
    text = replace_once(text, anchor + f'    if ({condition}) {{', anchor + f'    if ({low}) {{')
    return text.encode()


def prepare(rom: Path, generated: Path, output: Path, crowd: bool = True) -> dict:
    image = rom.read_bytes()
    if len(image) != 0x1000000 or hashlib.sha256(image).hexdigest() != ROM_SHA256:
        raise ValueError('Pinned PAL ROM digest mismatch')

    files, functions = {}, {}
    for key, profile in PROFILES.items():
        if key != TRAINING and not crowd:
            continue
        offset, size = profile['rom'], profile['size']
        if hashlib.sha256(image[offset:offset + size]).hexdigest() != profile['body_sha256']:
            raise ValueError(f'Pinned PAL audio body digest mismatch at {key}')
        original = f'func_{key}_resident'
        result = derive((generated / (original + '.c')).read_bytes(), key)
        filename = f'pal_full_audio_{key}.cpp'
        files[filename] = result
        functions[key] = dict(
            original_entry='0x' + key, original_symbol=original,
            original_rom=f'0x{offset:X}', original_size=size,
            original_body_sha256=profile['body_sha256'], original_source_sha256=profile['source_sha256'],
            entry=f'iss2000_pal_full_audio_{key}', file=filename,
            generated_sha256=hashlib.sha256(result).hexdigest(),
            changed_branch=f"0x{profile['branch']:08X}",
            low_path='sequence 0x1D only' if key == TRAINING else 'crowd')
    receipt = dict(schema=1, attribution='djultra64', revision='iss2000-pal-en-de-rev0',
                   rom_sha256=ROM_SHA256, crowd=crowd, functions=functions,
                   preserved=['High preference and getter', 'commentary decision at 8004C350',
                              'simulation timing', 'voice limits', 'DMA and RSP'],
                   no_game_execution=True)
    files['receipt.json'] = (json.dumps(receipt, indent=2) + '\n').encode()
    if output.is_symlink() or any(p.is_symlink() for p in output.absolute().parents):
        raise ValueError('PAL audio output paths must not contain symlinks')
    if output.exists():
        if not output.is_dir() or set(p.name for p in output.iterdir()) != set(files) or any(
                (output / name).is_symlink() or not (output / name).is_file() or
                (output / name).read_bytes() != data for name, data in files.items()):
            raise ValueError('Refusing to alter existing PAL audio derivatives')
        return receipt
    output.mkdir(parents=True, exist_ok=False)
    for name, data in files.items():
        with (output / name).open('xb') as target:
            target.write(data)
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--rom', required=True, type=Path)
    parser.add_argument('--generated', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--mode', choices=('training', 'full'), default='full')
    args = parser.parse_args()
    print(json.dumps(prepare(args.rom, args.generated, args.output, crowd=args.mode == 'full'), indent=2))


if __name__ == '__main__':
    main()
