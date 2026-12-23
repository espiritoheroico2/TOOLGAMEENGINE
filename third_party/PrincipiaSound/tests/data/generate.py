#!/usr/bin/env python3
"""Recria os arquivos desta pasta: python generate.py <ffmpeg> [pasta de saida] [segundos]

O som e sintetico (sem direitos de terceiros). Os codificadores sao os do ffmpeg (libmp3lame, libvorbis,
libopus, flac), e as referencias *.ref.flac sao o que o ffmpeg decodifica, em 24 bits.
"""
import array, math, os, random, subprocess, sys, wave

ff = sys.argv[1]
out = sys.argv[2] if len(sys.argv) > 2 else os.path.dirname(os.path.abspath(__file__))
secs = float(sys.argv[3]) if len(sys.argv) > 3 else 0.6


def run(*a):
    subprocess.run([ff, "-hide_banner", "-loglevel", "error", "-y", "-bitexact", *a], check=True, cwd=out)


def source(name, rate, channels):
    """Acorde com vibrato, sopro e batidas secas: exercita bloco longo, bloco curto e estereo."""
    rnd = random.Random(7)
    pcm = array.array("h")
    for i in range(int(rate * secs)):
        t = i / rate
        beat = math.exp(-((t % 0.21) * 60.0))
        for c in range(channels):
            v = 0.22 * math.sin(2 * math.pi * 440 * (1 + c * 0.25) * t + 3 * math.sin(2 * math.pi * 5 * t))
            v += 0.10 * math.sin(2 * math.pi * 3111 * t + c) + 0.05 * math.sin(2 * math.pi * 97 * (c + 1) * t)
            v += beat * 0.45 * rnd.uniform(-1, 1) + 0.01 * rnd.uniform(-1, 1)
            pcm.append(max(-32768, min(32767, round(v * 32767))))
    with wave.open(os.path.join(out, name), "wb") as w:
        w.setnchannels(channels)
        w.setsampwidth(2)
        w.setframerate(rate)
        w.writeframes(pcm.tobytes())


source("src.wav", 44100, 2)
source("tmp_mono.wav", 22050, 1)
source("tmp_6ch.wav", 48000, 6)

run("-i", "src.wav", "-c:a", "flac", "-sample_fmt", "s16", "src16.flac")
run("-i", "tmp_mono.wav", "-af", "volume=0.7", "-c:a", "pcm_s24le", "mono24.wav")
run("-i", "mono24.wav", "-c:a", "flac", "-sample_fmt", "s32", "-compression_level", "12", "-frame_size", "1111", "mono24.flac")
run("-i", "src.wav", "-c:a", "libmp3lame", "-b:a", "128k", "cbr128.mp3")
run("-i", "src.wav", "-c:a", "libmp3lame", "-q:a", "2", "-joint_stereo", "0", "vbr2.mp3")
run("-i", "tmp_mono.wav", "-c:a", "libmp3lame", "-b:a", "48k", "mpeg2.mp3")
run("-i", "tmp_mono.wav", "-ar", "11025", "-c:a", "libmp3lame", "-b:a", "24k", "mpeg25.mp3")
run("-i", "src.wav", "-c:a", "libvorbis", "-q:a", "4", "q4.ogg")
run("-i", "tmp_mono.wav", "-c:a", "libvorbis", "-q:a", "0", "mono.ogg")
run("-i", "tmp_6ch.wav", "-t", "0.25", "-c:a", "libvorbis", "-q:a", "2", "six.ogg")
run("-i", "src.wav", "-c:a", "libopus", "-b:a", "48k", "-t", "0.2", "opus.ogg")
run("-i", "src.wav", "-c:a", "aac", "-t", "0.2", "aac.m4a")
run("-i", "src.wav", "-i", "tmp_mono.wav", "-map", "0", "-map", "0", "-map", "1", "-map", "0", "-map", "1",
    "-c:a:0", "libopus", "-b:a:0", "32k", "-c:a:1", "libvorbis", "-q:a:1", "1", "-c:a:2", "libmp3lame", "-b:a:2", "32k",
    "-c:a:3", "flac", "-sample_fmt:a:3", "s16", "-c:a:4", "pcm_s16le", "-metadata:s:a:1", "language=por", "-metadata:s:a:1", "title=Falas",
    "multi.mkv")
# WebM ao vivo: segmento e clusters sem tamanho declarado, com uma trilha de video no meio.
run("-f", "lavfi", "-i", "testsrc=size=64x48:rate=10:duration=%g" % secs, "-i", "src.wav", "-c:v", "libvpx", "-b:v", "20k", "-c:a", "libvorbis",
    "-q:a", "1", "-f", "webm", "-live", "1", "live.webm")

# WAV comprimido. O WAV que o ffmpeg decodifica de volta serve de referencia.
for codec, src in [("adpcm_ima_wav", "src.wav"), ("adpcm_ms", "src.wav"), ("pcm_alaw", "src.wav"), ("pcm_mulaw", "src.wav"),
                   ("adpcm_ima_wav", "tmp_mono.wav"), ("adpcm_ms", "tmp_mono.wav")]:
    name = codec + ("_mono" if src == "tmp_mono.wav" else "")
    run("-i", src, "-c:a", codec, name + ".wav")
    run("-i", name + ".wav", "-c:a", "flac", "-sample_fmt", "s16", name + ".ref.flac")

for f in ["cbr128.mp3", "vbr2.mp3", "mpeg2.mp3", "mpeg25.mp3", "q4.ogg", "mono.ogg", "six.ogg"]:
    run("-i", f, "-c:a", "flac", "-sample_fmt", "s32", "-bits_per_raw_sample", "24", f.replace(".", "_") + ".ref.flac")
for f in ["tmp_mono.wav", "tmp_6ch.wav"]:
    os.remove(os.path.join(out, f))
