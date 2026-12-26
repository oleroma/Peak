"""Has the invaders' lines spoken by VoxCPM2 (text to speech, Apache-2.0). No voice is a real person's: each is made from the description below.

    python Tools/sound/speak.py <folder of the model> <folder for the results>

Needs voxcpm, torch 2.8 and soundfile, and runs without a graphics card, about ten seconds for each second of speech.
Lines that are there already are kept, so delete what should be said again. recordings.py puts them into the game.
"""
import pathlib
import sys

FIGHT = "in the middle of a gunfight"
# The coalition, as Olex wants it: Russian, Chinese and Arabic. Every man speaks his own language.
MEN = [
    ("ru", "A male soldier in his forties, rough deep chest voice"),
    ("zh", "A male soldier in his thirties, hoarse low voice"),
    ("ar", "A male soldier in his forties, deep gravelly voice"),
    ("ru", "A male soldier in his twenties, hard sharp voice"),
    ("zh", "A male sergeant in his fifties, heavy commanding voice"),
    ("ar", "A male soldier in his late twenties, strong resonant voice")]
HOW = {
    "Contact": f"yelling at the top of his lungs {FIGHT}, alarmed, urgent",
    "Order": f"yelling a command at the top of his lungs {FIGHT}, furious, short",
    "Moving": f"yelling to his comrades {FIGHT}, short, while running, out of breath",
    "Reloading": f"yelling to his comrades {FIGHT}, short, in a hurry",
    "Doubt": "low tense voice, half to himself, suspicious, listening",
    "ManDown": f"yelling in shock {FIGHT}, voice breaking",
    "Hurt": "crying out in sudden pain, hit by a bullet, gasping, teeth clenched",
    "Dying": "dying, very weak broken voice, groaning, gasping for air, slow"}
# By language and call: two lines for its first man, two for its second.
LINES = {
    "ru": {
        "Contact": ["Контакт! Вон он!", "Вижу его! Огонь!", "Он здесь! Огонь!", "Контакт справа!"],
        "Order": ["Обходи слева!", "Вперёд! Вперёд!", "Окружай его!", "Дави его! Дави!"],
        "Moving": ["Пошёл!", "Я пошёл, прикрой!", "Двигаюсь!", "Прикрывай!"],
        "Reloading": ["Перезарядка!", "Пустой! Прикрой!", "Меняю магазин!", "Перезаряжаюсь!"],
        "Doubt": ["Что это было?", "Там кто-то есть.", "Слышал?", "Кто здесь?"],
        "ManDown": ["Наш упал!", "Он убит! Убит!", "У нас потери!", "Минус один у нас!"],
        "Hurt": ["А-а! Зацепило!", "А-а! Чёрт!", "А-а-а! Задело!", "А-а! Я ранен!"],
        "Dying": ["А-а... помогите...", "Не могу... дышать...", "Ребята... а-а...", "М-м-м... а-а..."]},
    "zh": {
        "Contact": ["发现目标！开火！", "他在那边！", "有敌人！开火！", "在前面！打！"],
        "Order": ["从左边包抄！", "快上！快！", "包围他！", "压住他！别停！"],
        "Moving": ["我上了！", "我上！掩护我！", "我现在过去！", "快！跟上我！"],
        "Reloading": ["我没子弹了！", "正在换弹夹！", "等一下！换弹夹！", "正在换弹！"],
        "Doubt": ["什么声音？", "谁在那儿？", "你听见了吗？", "那边有人。"],
        "ManDown": ["有人倒下了！", "他中弹了！", "我们的人倒了！", "他死了！"],
        "Hurt": ["啊！我中弹了！", "啊！该死！", "啊——！打中我了！", "啊！我受伤了！"],
        "Dying": ["啊……救我……", "我……喘不过气……", "救……命……", "呃……啊……"]},
    "ar": {
        "Contact": ["هناك! أطلقوا النار!", "إنه هناك!", "أمامنا!", "أراه! أطلقوا النار!"],
        "Order": ["من اليسار!", "تقدموا!", "حاصروه!", "اضغطوا عليه! هيا!"],
        "Moving": ["أنا أتحرك!", "غطوني الآن!", "أتقدم! غطوني!", "هيا! هيا!"],
        "Reloading": ["أبدل المخزن!", "نفدت الذخيرة!", "نفدت ذخيرتي!", "أبدل المخزن!"],
        "Doubt": ["ما هذا الصوت؟", "من هناك؟", "هل سمعت ذلك؟", "هناك أحد."],
        "ManDown": ["سقط رجل!", "لقد أصابوه!", "سقط واحد منا!", "قتلوه! قتلوه!"],
        "Hurt": ["آه! أصبت!", "آه! اللعنة!", "آآه! أصابني!", "آه! أنا مصاب!"],
        "Dying": ["آه... النجدة...", "لا أستطيع... التنفس...", "ساعدوني... آه...", "آه... آه..."]}}

# Which try was the clearest, where the first was not.
TRY = {"Moving_2_2": 2, "Reloading_2_1": 2, "Reloading_2_2": 3, "Moving_3_2": 1, "Moving_5_1": 2, "Moving_5_2": 2, "Reloading_5_1": 1, "Reloading_6_1": 2, "Reloading_6_2": 1, "Order_3_1": 1, "Order_3_2": 1, "Reloading_3_2": 3, "ManDown_4_1": 1, "Hurt_4_1": 2, "Contact_6_1": 3}


def main():
    import soundfile
    import torch
    from voxcpm import VoxCPM

    out = pathlib.Path(sys.argv[2]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    model = VoxCPM.from_pretrained(sys.argv[1], load_denoiser=False, optimize=False)

    def say(name, text, seed, **more):
        path = out / f"{name}.wav"
        if not path.exists():
            torch.manual_seed(seed)
            wave = model.generate(text=text, cfg_value=2.0, inference_timesteps=10, max_len=40, **more)
            soundfile.write(path, wave, model.tts_model.sample_rate)
            print(name, round(len(wave) / model.tts_model.sample_rate, 2), flush=True)
        return path

    for man, (language, who) in enumerate(MEN, 1):
        lines = LINES[language]
        own = 0 if man <= 3 else 2
        # His voice is born once and then kept: everything else he says is said by the man of this clip.
        first = say(f"Voice_{man}", f"({who}, {HOW['Contact']}){' '.join(lines['Contact'][own:own + 2])}", man)
        for bark, how in HOW.items():
            for take in (1, 2):
                line = lines[bark][own + take - 1]
                if bark in ("Doubt", "Dying"):  # after the shouting clip he would shout these too
                    say(f"{bark}_{man}_{take}", f"({who}, {how}){line}", man)
                else:
                    say(f"{bark}_{man}_{take}", f"({how}){line}", man * 100 + take + 1000 * TRY.get(f"{bark}_{man}_{take}", 0), reference_wav_path=str(first))


main()
