import sys, shutil, re, json, traceback
from pathlib import Path

PITCH = ["Do","Do#","Re","Re#","Mi","Fa","Fa#","Sol","Sol#","La","La#","Si"]

def analyze(path):
    import numpy as np, librosa
    y, sr = librosa.load(path, sr=22050, mono=True)
    harm, perc = librosa.effects.hpss(y)
    bpm = float(np.atleast_1d(librosa.beat.beat_track(y=perc, sr=sr)[0])[0])
    while 0 < bpm < 70: bpm *= 2
    while bpm > 180: bpm /= 2
    chroma = librosa.feature.chroma_cqt(y=harm, sr=sr).mean(axis=1)
    # Perfiles Krumhansl-Schmuckler
    major = [6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88]
    minor = [6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17]
    _, key = max((np.corrcoef(chroma, np.roll(p, i))[0,1], f"{PITCH[i]} {m}")
                 for i in range(12) for p, m in ((major,"mayor"), (minor,"menor")))
    return round(bpm, 1), key

def main(src, out):
    out = Path(out); work = out/"_tmp"; work.mkdir(parents=True, exist_ok=True)
    def status(msg): (out/"status.txt").write_text(msg, encoding="utf-8")

    status("Analizando tempo y tonalidad...")
    import static_ffmpeg; static_ffmpeg.add_paths()
    song = work/("song" + Path(src).suffix); shutil.copy(src, song)
    bpm, key = analyze(song)
    info = f"{bpm} BPM  |  {key}"
    (out/"info.txt").write_text(info, encoding="utf-8")

    from audio_separator.separator import Separator
    models = Path(__file__).parent/"models"

    def split(audio, model, folder):
        d = work/folder; d.mkdir(exist_ok=True)
        s = Separator(output_dir=str(d), model_file_dir=str(models), output_format="WAV")
        s.load_model(model_filename=model)
        res = {}
        for f in s.separate(str(audio)):
            p = d/Path(f).name
            res[re.findall(r"\(([^)]*)\)", p.name)[-1].lower()] = p
        return res

    def keep(p, name, sub=""):
        (out/sub).mkdir(exist_ok=True)
        shutil.move(str(p), str(out/sub/f"{name} - {bpm}bpm {key}.wav"))

    status(info + "  |  1/3 Separando instrumentos...")
    st = split(song, "htdemucs_6s.yaml", "a")
    for n, label in (("bass","Bajo"),("guitar","Guitarra"),("piano","Piano"),("other","Otros")):
        keep(st[n], label)

    status(info + "  |  2/3 Separando la bateria...")
    try:
        parts = split(st["drums"], "MDX23C-DrumSep-aufr33-jarredou.ckpt", "b")
        labels = dict(kick="Bombo", snare="Caja", toms="Toms", hh="Hihat", ride="Ride", crash="Crash")
        for n, p in parts.items(): keep(p, labels.get(n, n))
        keep(st["drums"], "Bateria completa", "grupos")
    except Exception:
        traceback.print_exc(); keep(st["drums"], "Bateria")

    status(info + "  |  3/3 Separando las voces...")
    try:
        v = split(st["vocals"], "mel_band_roformer_karaoke_aufr33_viperx_sdr_10.1956.ckpt", "c")
        keep(v["vocals"], "Voz principal"); keep(v["instrumental"], "Coros")
        keep(st["vocals"], "Voces completas", "grupos")
    except Exception:
        traceback.print_exc(); keep(st["vocals"], "Voces")

    shutil.rmtree(work, ignore_errors=True)
    status("LISTO")

if __name__ == "__main__":
    out = Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
    # Todo al log: evita que el proceso se bloquee al llenar la tuberia
    sys.stdout = sys.stderr = open(out/"log.txt", "w", encoding="utf-8", buffering=1)
    try:
        main(sys.argv[1], out)
    except Exception as e:
        traceback.print_exc()
        (out/"status.txt").write_text(f"ERROR: {e}", encoding="utf-8")
