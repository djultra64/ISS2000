"""Prepare RT64's PAL High perspective adjustment without editing the dependency.

Original project work by djultra64.
"""
import argparse
import hashlib
import json
from pathlib import Path

SOURCE_SHA256 = 'cf04cb4da1bc39ab60cb24c92c0668385632ab7c6894157e6857c93252a39de9'
ANCHOR = '            float projRatioScale = adjustAspectRatio ? (1.0f / p.aspectRatioScale) : 1.0f;'
ADJUSTMENT = r"""
            // ISS2000 PAL High uses a 4:3 camera on a 640x544 viewport.
            // RT64 already cancels the VI-to-output stretch. Account for the
            // viewport's non-square pixels once, before adjusting both frames.
            if (adjustAspectRatio && p.aspectRatioScale > 1.0f && !workload.debuggerCamera.enabled &&
                proj.type == Projection::Type::Perspective && viewportOrigin == G_EX_ORIGIN_NONE &&
                fbPair.colorImage.width == 640) {
                const auto &vp = drawData.rspViewports[proj.transformsIndex];
                const auto &camera = drawData.projTransforms[proj.transformsIndex];
                constexpr float cameraAspect = 4.0f / 3.0f;
                const float x = camera[0][0], y = camera[1][1];
                if (vp.scale.x == 320.0f && vp.scale.y == 272.0f &&
                    vp.translate.x == 320.0f && vp.translate.y == 272.0f &&
                    x > 0.0f && std::abs(y - x * cameraAspect) < 0.0001f) {
                    projRatioScale *= cameraAspect * float(vp.scale.y) / float(vp.scale.x);
                }
            }
"""


def prepare(source: Path, output: Path):
    raw = source.read_bytes()
    if hashlib.sha256(raw).hexdigest() != SOURCE_SHA256:
        raise ValueError('Pinned RT64 projection processor source digest mismatch')
    text = raw.decode()
    if text.count(ANCHOR) != 1:
        raise ValueError('Reviewed projection adjustment is not unique')
    generated = text.replace(ANCHOR, ANCHOR + ADJUSTMENT).encode()
    receipt = dict(schema=1, attribution='djultra64', source_sha256=SOURCE_SHA256,
                   generated_sha256=hashlib.sha256(generated).hexdigest(),
                   behavior='Correct centered PAL High 4:3 perspective in widescreen before interpolation.')
    files = {'rt64_projection_processor.cpp': generated,
             'receipt.json': (json.dumps(receipt, indent=2) + '\n').encode()}
    if output.is_symlink() or any(p.is_symlink() for p in output.absolute().parents):
        raise ValueError('Projection output paths must not contain symlinks')
    if output.exists():
        for name, data in files.items():
            path = output / name
            if path.is_symlink() or not path.is_file() or path.read_bytes() != data:
                raise ValueError('Refusing to overwrite changed private projection output')
        return
    output.mkdir(parents=True)
    for name, data in files.items():
        with (output / name).open('xb') as target:
            target.write(data)


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    prepare(args.source, args.output)
