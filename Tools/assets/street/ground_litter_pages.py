"""Draws what is printed on the paper that lies in the street: two sheets of pictures in Assets/Built/Street/Pages.

    /opt/bl/bin/python Tools/assets/street/ground_litter_pages.py

Pages_Color.jpg has 5 x 4 office pages (CELLS says which is where), Pages_Normal.jpg their folds and creases.
Packaging_Color.jpg has cups, wrappers, flyers, cans and cartons (PARTS). All firms, names and numbers are invented.
Drawn from nothing with Pillow and the fonts of the machine, so it is all ours.
"""
import math
import pathlib
import random

import numpy
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[3]
OUT = ROOT / "Assets" / "Built" / "Street" / "Pages"
SIZE, COLUMNS, ROWS = 2048, 5, 4
CELLS = ["letter", "letter2", "table", "invoice", "bars", "plan", "form", "coffee", "news", "yellow", "pink", "stamped", "burnt", "blank", "blank2",
         "envelopes", "legal", "curve", "mail", "flyer"]
W, H = 816, 1056                # one page of Letter while it is drawn, 96 dots to the inch
FONT = "/usr/share/fonts/truetype/"
FACES = {"serif": "liberation/LiberationSerif-Regular.ttf", "serifb": "liberation/LiberationSerif-Bold.ttf", "sans": "liberation/LiberationSans-Regular.ttf",
         "sansb": "liberation/LiberationSans-Bold.ttf", "mono": "liberation/LiberationMono-Regular.ttf", "monob": "liberation/LiberationMono-Bold.ttf",
         "book": "crosextra/Caladea-Regular.ttf", "bookb": "crosextra/Caladea-Bold.ttf", "bookbi": "crosextra/Caladea-BoldItalic.ttf"}
SENTENCES = """Please find enclosed the revised schedule for the third quarter.
We refer to our telephone conversation of last Tuesday.
The figures on page two replace those you received in October.
As agreed, the deposit will be returned within thirty days.
Kindly sign both copies and return one of them to this office.
The tenant shall give notice in writing not later than the first of the month.
All amounts are stated in dollars unless noted otherwise.
Our engineers inspected the ceiling above the nineteenth floor.
No further action is required at this time.
Should you have any questions, please do not hesitate to call.
The committee approved the minutes of the previous meeting.
Costs for heating and cleaning rose by four per cent.
A copy of the certificate is attached to this letter.
The lifts in the east lobby will be out of service on Friday.
We regret the delay and thank you for your patience.
Claims must be filed before the end of the calendar year.
The new carpet will be laid over the weekend.
Deliveries go to the loading dock on the north side.""".split("\n")
FIRMS = [("HALLORAN & VOSS", "Attorneys at Law", "Cedar Plaza, 19th Floor"), ("Northmoor Actuarial", "Pensions and Risk", "Cedar Plaza, 11th Floor"),
         ("TESSLER QUADE", "Architects", "Cedar Plaza, 8th Floor"), ("Brightwater Freight", "Shipping and Customs", "Cedar Plaza, 14th Floor"),
         ("Larkin Dental Supply", "Since 1961", "Cedar Plaza, 4th Floor")]
NAMES = ["R. Ostrander", "M. Delacroix", "T. Abernath", "J. Sorrentine", "P. Wexley", "L. Marchetta", "D. Okonjo", "S. Lindqvist"]


def font(face, size):
    return ImageFont.truetype(FONT + FACES[face], size)


class Page:
    def __init__(self, seed, paper=(236, 234, 228), size=(W, H)):
        self.r = random.Random(seed)
        self.i = Image.new("RGB", size, paper)
        self.d = ImageDraw.Draw(self.i)

    def text(self, x, y, words, face="serif", size=15, ink=(38, 38, 42), right=False, middle=False):
        f = font(face, size)
        wide = self.d.textlength(words, font=f)
        self.d.text((x - wide if right else x - wide / 2 if middle else x, y), words, font=f, fill=ink)
        return wide

    def paragraph(self, x, y, wide, lines, face="serif", size=15, lead=1.35, ink=(38, 38, 42)):
        f, words, n = font(face, size), [], 0
        while n < lines:
            if not words:
                words = self.r.choice(SENTENCES).split() 
            line = []
            while words and self.d.textlength(" ".join(line + words[:1]), font=f) < wide:
                line.append(words.pop(0))
                if not words and n < lines - 1:
                    words = self.r.choice(SENTENCES).split()
            self.d.text((x, y), " ".join(line), font=f, fill=ink)
            y, n = y + size * lead, n + 1
            if n == lines - 1:
                words = words[:4]
        return y

    def rule(self, x0, y0, x1, y1, ink=(60, 60, 64), wide=1):
        self.d.line((x0, y0, x1, y1), fill=ink, width=wide)

    def scrawl(self, x, y, wide, high=16, ink=(28, 40, 110), pen=2):
        """Handwriting that one cannot read: loops that lean and wander."""
        points, t, end = [], 0.0, x + wide
        while x < end:
            if self.r.random() < 0.055:
                if len(points) > 3:
                    self.d.line(points, fill=ink, width=pen, joint="curve")
                points, x = [], x + high * 0.4
            t += 0.9
            tall = high * (1.0 if self.r.random() < 0.2 else 0.45)
            x += high * 0.085
            points.append((x + math.cos(t) * high * 0.16 + math.sin(t) * high * 0.1, y - max(math.sin(t), -0.4) * tall + self.r.uniform(-1, 1)))
        if len(points) > 3:
            self.d.line(points, fill=ink, width=pen, joint="curve")

    def head(self, firm, ink):
        name, trade, floor = FIRMS[firm]
        self.d.rectangle((70, 62, 118, 110), fill=ink)
        self.d.polygon([(78, 102), (94, 70), (110, 102)], fill=(236, 234, 228))
        self.text(132, 60, name, "bookb", 32, ink)
        self.text(133, 96, trade, "book", 15, (90, 90, 95))
        self.text(W - 70, 64, floor, "sans", 12, (90, 90, 95), right=True)
        self.text(W - 70, 80, "New York", "sans", 12, (90, 90, 95), right=True)
        self.rule(70, 122, W - 70, 122, ink, 2)


def letter(seed, firm, ink):
    p = Page(seed)
    p.head(firm, ink)
    p.text(80, 165, p.r.choice(["October 9", "November 14", "December 2"]), size=16)
    for n, line in enumerate((p.r.choice(NAMES), "Brightwater Freight", "410 Tarrant Street", "New York")):
        p.text(80, 205 + n * 21, line, size=16)
    p.text(80, 312, "Re: lease of the storage rooms, second notice", "serifb", 17)
    y = 350
    for n in (5, 7, 4, 6):
        y = p.paragraph(80, y, W - 160, n, size=16) + 16
    p.text(80, y + 6, "Yours sincerely,", size=16)
    p.scrawl(86, y + 62, 170, 34, pen=3)
    p.text(80, y + 90, p.r.choice(NAMES), size=16)
    p.text(W / 2, H - 54, "Page 1 of 3", "sans", 11, (110, 110, 115), middle=True)
    return p.i


def table(seed):
    p = Page(seed, (233, 234, 232))
    p.text(60, 54, "Operating statement by floor", "sansb", 26)
    p.text(60, 88, "Cedar Plaza, third quarter, in thousands", "sans", 14, (95, 95, 100))
    left, top, wide, high = 60, 126, W - 120, 25
    columns = [0, 170, 262, 354, 446, 538, 616]
    p.d.rectangle((left, top, left + wide, top + high), fill=(52, 66, 92))
    for x, name in zip(columns, ("Item", "Jul", "Aug", "Sep", "Total", "Plan", "%")):
        p.text(left + x + 6, top + 5, name, "sansb", 13, (240, 240, 240))
    for n in range(1, 33):
        y = top + n * high
        if n % 8 == 0:
            p.d.rectangle((left, y, left + wide, y + high), fill=(206, 211, 219))
        elif n % 2:
            p.d.rectangle((left, y, left + wide, y + high), fill=(224, 226, 227))
        p.text(left + 6, y + 5, p.r.choice(["Heating", "Cleaning", "Lifts", "Guards", "Repairs", "Water", "Insurance", "Rent", "Phones", "Glass"]) if n % 8 else "Subtotal", "sans" if n % 8 else "sansb", 13)
        for x in columns[1:]:
            p.text(left + x + 74, y + 5, f"{p.r.uniform(1, 980):,.1f}", "mono", 12, (40, 40, 44) if p.r.random() > 0.08 else (170, 40, 36), right=True)
    for x in columns[1:]:
        p.rule(left + x, top, left + x, top + 33 * high, (170, 174, 180))
    p.paragraph(60, 980, W - 120, 2, "sans", 12, ink=(100, 100, 104))
    return p.i


def invoice(seed, paper=(236, 234, 228), ink=(150, 38, 34)):
    p = Page(seed, paper)
    p.text(64, 56, "INVOICE", "sansb", 46, ink)
    p.text(W - 64, 62, "No. 20418", "monob", 20, right=True)
    p.text(W - 64, 90, "Larkin Dental Supply", "sans", 15, right=True)
    p.text(W - 64, 110, "Cedar Plaza, 4th Floor", "sans", 13, (95, 95, 100), right=True)
    p.d.rectangle((64, 160, 390, 268), outline=(90, 90, 95))
    p.text(74, 168, "Bill to", "sansb", 12, (95, 95, 100))
    for n, line in enumerate((p.r.choice(NAMES), "Room 1407", "Accounts")):
        p.text(74, 190 + n * 22, line, "sans", 16)
    top = 300
    p.d.rectangle((64, top, W - 64, top + 28), fill=ink)
    for x, name in ((74, "Qty"), (140, "Description"), (560, "Each"), (672, "Amount")):
        p.text(x, top + 6, name, "sansb", 14, (240, 238, 232))
    for n in range(14):
        y = top + 34 + n * 30
        if n < 11:
            p.text(80, y, str(p.r.randint(1, 48)), "mono", 15)
            p.text(140, y, p.r.choice(["Mirror, handle 14 cm", "Gloves, box of 100", "Tray, steel", "Lamp, spare bulb", "Cement, 40 g", "Paper cups, white", "Delivery"]), "sans", 15)
            p.text(640, y, f"{p.r.uniform(2, 90):.2f}", "mono", 15, right=True)
            p.text(744, y, f"{p.r.uniform(20, 900):.2f}", "mono", 15, right=True)
        p.rule(64, y + 24, W - 64, y + 24, (180, 178, 172))
    p.text(560, 772, "Total", "sansb", 20)
    p.text(748, 772, "$ 3,184.20", "monob", 20, right=True)
    p.rule(550, 802, W - 64, 802, wide=3)
    p.paragraph(64, 870, 420, 5, "sans", 13, ink=(80, 80, 85))
    return p.i


def bars(seed):
    p = Page(seed, (237, 237, 235))
    p.d.rectangle((0, 0, W, 96), fill=(28, 74, 96))
    p.text(60, 28, "Traffic through the port", "sansb", 34, (238, 240, 240))
    y = p.paragraph(60, 124, W - 120, 4, "sans", 16)
    left, low, high = 100, 640, 390
    for n in range(6):
        p.rule(left, low - n * 78, W - 70, low - n * 78, (200, 200, 202))
        p.text(left - 12, low - n * 78 - 8, str(n * 20), "sans", 13, (100, 100, 105), right=True)
    for n in range(8):
        a, b = p.r.uniform(0.25, 1), p.r.uniform(0.2, 0.9)
        x = left + 16 + n * 78
        p.d.rectangle((x, low - high * a, x + 28, low), fill=(28, 92, 122))
        p.d.rectangle((x + 30, low - high * b, x + 58, low), fill=(224, 140, 44))
        p.text(x + 29, low + 8, str(2017 + n), "sans", 13, (100, 100, 105), middle=True)
    p.rule(left, low, W - 70, low, wide=3)
    y = 700
    for n in (6, 6):
        y = p.paragraph(60, y, W - 120, n, "sans", 16) + 18
    p.text(W - 60, H - 50, "Brightwater Freight    12", "sans", 12, (110, 110, 115), right=True)
    return p.i


def plan(seed):
    p = Page(seed, (232, 235, 236))
    ink = (34, 52, 84)
    p.d.rectangle((40, 40, W - 40, H - 40), outline=ink, width=3)
    x0, y0, x1, y1 = 90, 90, W - 90, 760
    p.d.rectangle((x0, y0, x1, y1), outline=ink, width=9)
    p.d.rectangle((330, 330, 490, 520), outline=ink, width=7)
    for x in (330, 383, 437):
        p.d.rectangle((x, 330, x + 53, 392), outline=ink, width=3)
        p.rule(x, 330, x + 53, 392, ink)
        p.rule(x + 53, 330, x, 392, ink)
    for n in range(11):
        p.rule(340 + n * 14, 440, 340 + n * 14, 512, ink)
    for x, a, b in ((250, 90, 280), (570, 90, 300), (410, 90, 250), (250, 570, 760), (420, 600, 760), (600, 560, 760)):
        p.rule(x, a, x, b, ink, 5)
    for y, a, b in ((280, 90, 200), (300, 570, 726), (570, 90, 210), (560, 600, 680)):
        p.rule(a, y, b, y, ink, 5)
    for x, y, a in ((250, 230, 0), (570, 250, 90), (250, 620, 180), (600, 610, 270)):
        p.d.arc((x - 50, y - 50, x + 50, y + 50), a, a + 90, fill=ink, width=2)
    for x in range(90, W - 80, 159):
        for y in (90, 760):
            p.d.rectangle((x - 9, y - 9, x + 9, y + 9), fill=ink)
        p.text(x, 50, "ABCDE"[min((x - 90) // 159, 4)], "sans", 17, ink, middle=True)
    for x, y, name in ((170, 180, "14.01"), (330, 160, "14.02"), (490, 160, "14.03"), (650, 190, "14.04"), (170, 440, "14.11"), (650, 440, "14.05"), (170, 680, "14.10"), (330, 680, "14.09"), (510, 680, "14.08"), (660, 680, "14.06")):
        p.text(x, y, name, "sans", 17, ink, middle=True)
    p.rule(90, 800, W - 90, 800, ink)
    p.text(W / 2, 806, "38.40", "sans", 15, ink, middle=True)
    p.d.rectangle((W - 360, 860, W - 40, H - 40), outline=ink, width=3)
    p.text(W - 344, 870, "TESSLER QUADE", "bookb", 28, ink)
    p.text(W - 344, 908, "Cedar Plaza, 14th floor", "sans", 16, ink)
    p.text(W - 344, 932, "Partitions, scale 1:100", "sans", 16, ink)
    p.text(W - 344, 972, "A-214", "sansb", 32, ink)
    p.paragraph(64, 866, 330, 8, "sans", 12, ink=ink)
    return p.i


def form(seed, paper=(236, 235, 230), ink=(48, 60, 58)):
    p = Page(seed, paper)
    p.text(56, 46, "REQUEST FOR ACCESS AFTER HOURS", "sansb", 25, ink)
    p.text(56, 80, "Fill in with ballpoint. Leave the grey fields blank.", "sans", 13, ink)
    y = 112
    for n in range(9):
        high = 62
        cut = p.r.choice([0, W // 2, W // 3])
        p.d.rectangle((56, y, W - 56, y + high), outline=ink, width=2)
        for x in ([56] if not cut else [56, cut]):
            if x != 56:
                p.rule(x, y, x, y + high, ink, 2)
            p.text(x + 6, y + 4, p.r.choice(["Name", "Firm", "Floor", "Telephone", "Date", "Purpose", "Number of persons", "Licence plate"]), "sans", 12, ink)
            if p.r.random() < 0.85:
                p.scrawl(x + 22, y + 48, p.r.uniform(130, 240), 24, pen=3)
        y += high
    y += 20
    for n in range(7):
        p.d.rectangle((62, y, 82, y + 20), outline=ink, width=2)
        if p.r.random() < 0.45:
            p.rule(60, y + 6, 70, y + 20, (28, 40, 110), 4)
            p.rule(70, y + 20, 92, y - 8, (28, 40, 110), 4)
        p.text(98, y + 2, p.r.choice(SENTENCES), "sans", 14, ink)
        y += 32
    p.d.rectangle((56, H - 150, W - 56, H - 56), outline=ink, width=2)
    p.d.rectangle((W - 300, H - 150, W - 56, H - 56), fill=tuple(int(c * 0.86) for c in paper), outline=ink, width=2)
    p.scrawl(90, H - 84, 240, 44, pen=4)
    return p.i


def news(seed):
    p = Page(seed, (207, 200, 184))
    ink = (44, 42, 40)
    p.text(W / 2, 28, "The Tarrant Street Courier", "bookb", 56, ink, middle=True)
    p.rule(36, 104, W - 36, 104, ink, 2)
    p.text(40, 108, "Vol. 84, No. 211", "serif", 13, ink)
    p.text(W - 40, 108, "Two dollars", "serif", 13, ink, right=True)
    p.rule(36, 128, W - 36, 128, ink, 2)
    p.text(38, 138, "City Council Votes to Keep", "serifb", 46, ink)
    p.text(38, 188, "the Night Ferry Running", "serifb", 46, ink)
    # A photograph: roofs before a pale sky, in the dots of a newspaper.
    photo = Image.new("L", (484, 300), 190)
    d = ImageDraw.Draw(photo)
    x = 0
    while x < 484:
        wide, high = p.r.randint(26, 70), p.r.randint(80, 230)
        d.rectangle((x, 300 - high, x + wide, 300), fill=p.r.randint(40, 120))
        for wx in range(x + 6, x + wide - 6, 10):
            for wy in range(306 - high, 296, 13):
                d.rectangle((wx, wy, wx + 4, wy + 6), fill=p.r.randint(60, 200))
        x += wide
    photo = photo.filter(ImageFilter.GaussianBlur(1.1))
    p.i.paste(Image.merge("RGB", [photo.point(lambda v, k=k: int(v * k)) for k in (0.95, 0.92, 0.86)]), (296, 250))
    p.text(296, 554, "The ferry at the east pier on Monday evening.", "serif", 13, ink)
    for x, top, lines in ((38, 252, 48), (296, 584, 27), (546, 584, 27)):
        p.paragraph(x, top, 232, lines, "serif", 13, 1.24, ink)
    p.rule(286, 250, 286, H - 40, (120, 114, 104))
    p.rule(537, 580, 537, H - 40, (120, 114, 104))
    return p.i


def legal(seed):
    p = Page(seed, (232, 210, 122))
    for y in range(120, H - 20, 34):
        p.rule(0, y, W, y, (150, 160, 170), 2)
    p.rule(110, 0, 110, H, (196, 90, 84), 2)
    p.rule(116, 0, 116, H, (196, 90, 84), 2)
    for n in range(19):
        if n not in (4, 11, 12):
            p.scrawl(136 + (40 if n % 5 == 2 else 0), 116 + n * 34, p.r.uniform(260, 620), 24, pen=3)
    return p.i


def curve(seed):
    p = Page(seed, (236, 236, 236))
    p.text(60, 60, "Mortality tables, revised", "bookb", 34, (96, 40, 60))
    y = p.paragraph(60, 116, W - 120, 5, "book", 16)
    p.d.rectangle((90, 240, W - 60, 620), outline=(90, 90, 95), width=2)
    for ink, k in (((160, 40, 60), 1.0), ((40, 90, 150), 0.72), ((90, 130, 60), 0.5)):
        p.d.line([(90 + t * 6.66, 615 - 360 * k * (t / 100) ** (1.4 + k) - 8 * math.sin(t * 0.2 + k * 9)) for t in range(100)], fill=ink, width=5, joint="curve")
    c = (250, 800)
    a = -90
    for share, ink in ((0.42, (96, 40, 60)), (0.27, (196, 150, 90)), (0.19, (60, 96, 120)), (0.12, (150, 160, 150))):
        p.d.pieslice((c[0] - 130, c[1] - 130, c[0] + 130, c[1] + 130), a, a + share * 360, fill=ink, outline=(236, 236, 236), width=3)
        a += share * 360
    p.paragraph(430, 690, 320, 12, "book", 15)
    p.text(60, H - 60, "Northmoor Actuarial", "book", 14, (110, 110, 115))
    return p.i


def mail(seed):
    p = Page(seed, (235, 235, 233))
    for n, (a, b) in enumerate((("From:", p.r.choice(NAMES)), ("To:", "Everyone on 14"), ("Subject:", "Cake at four, by the big window"))):
        p.text(64, 64 + n * 26, a, "sansb", 17)
        p.text(160, 64 + n * 26, b, "sans", 17)
    p.rule(64, 150, W - 64, 150, wide=2)
    y = 176
    for n in (3, 5, 2):
        y = p.paragraph(64, y, W - 128, n, "sans", 17) + 18
    for n in range(12):
        p.text(64, y + n * 20, "> " + p.r.choice(SENTENCES), "sans", 13, (110, 110, 130))
    return p.i


def flyer(seed):
    p = Page(seed, (222, 74, 40))
    p.d.polygon([(0, 700), (W, 420), (W, 860), (0, H)], fill=(244, 196, 60))
    p.d.ellipse((150, 330, 660, 840), fill=(40, 34, 60))
    p.d.ellipse((330, 510, 480, 660), fill=(222, 74, 40))
    p.d.ellipse((390, 570, 420, 600), fill=(240, 236, 226))
    p.text(W / 2, 60, "ROOFTOP", "sansb", 130, (244, 236, 214), middle=True)
    p.text(W / 2, 196, "RECORDS NIGHT", "sansb", 78, (40, 34, 60), middle=True)
    p.text(W / 2, 880, "Friday, 9 until late", "sansb", 50, (40, 34, 60), middle=True)
    p.text(W / 2, 950, "Tarrant Street 88, ring twice", "sans", 34, (40, 34, 60), middle=True)
    return p.i


def envelopes(seed):
    """Two on one cell: the front above, the back with its flap below."""
    p = Page(seed, (226, 221, 208))
    half = H // 2
    p.text(40, 36, "Halloran & Voss", "bookb", 21)
    p.text(40, 62, "Cedar Plaza, New York", "book", 14, (90, 90, 95))
    p.d.rectangle((W - 122, 30, W - 40, 128), fill=(64, 96, 132), outline=(230, 230, 224), width=4)
    p.text(W - 81, 60, "68", "bookb", 34, (232, 232, 226), middle=True)
    for n in range(5):
        p.d.arc((W - 300, 36 + n * 12, W - 100, 66 + n * 12), 200, 340, fill=(60, 60, 64), width=3)
    p.d.rounded_rectangle((250, 210, 600, 370), 14, fill=(214, 214, 212), outline=(168, 164, 152), width=2)
    for n, line in enumerate(("Mrs. L. Marchetta", "233 Orchard Row, Apt. 5C", "New York")):
        p.text(272, 232 + n * 34, line, "sans", 24)
    p.d.rectangle((0, half, W, H), fill=(219, 213, 198))
    shade = (184, 177, 160)
    p.d.line([(0, half + 6), (W / 2, half + 262), (W, half + 6)], fill=shade, width=5)
    p.d.line([(0, H - 6), (W / 2, half + 262), (W, H - 6)], fill=(200, 193, 177), width=4)
    return p.i


def worn(i, seed, dirt=0.5, print_=False, ring=False, wet=False, burnt=False):
    """What a minute on the road does to a page."""
    r = numpy.random.default_rng(seed)
    a = numpy.asarray(i, numpy.float32) / 255

    def cloud(cells):
        return numpy.asarray(Image.fromarray((r.random((cells * 4 // 3, cells)) * 255).astype("uint8")).resize(i.size, Image.BICUBIC), numpy.float32) / 255
    grime = cloud(5) * 0.5 + cloud(17) * 0.3 + cloud(60) * 0.2
    a *= (1 - dirt * 0.62 * numpy.clip(grime * 3.4 - 1.95, 0, 1))[..., None] * numpy.array([1.0, 0.985, 0.95]) ** (dirt * 1.5 * grime)[..., None]
    grit = (r.random(a.shape[:2]) < 0.0011 * dirt * numpy.clip(grime * 5 - 2.4, 0, 1.6)).astype(numpy.float32)
    grit = numpy.asarray(Image.fromarray((grit * 255).astype("uint8")).filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(0.6)), numpy.float32) / 255
    a *= (1 - 0.7 * grit)[..., None]
    y, x = numpy.mgrid[0 : i.height, 0 : i.width].astype(numpy.float32)
    if print_:  # the sole of a shoe: bars across, heel and ball, half of it missing
        c, s, ox, oy = math.cos(0.4 + seed), math.sin(0.4 + seed), W * r.uniform(0.35, 0.65), H * r.uniform(0.4, 0.6)
        u, v = (x - ox) * c + (y - oy) * s, -(x - ox) * s + (y - oy) * c
        half = 150 + 40 * numpy.sin(v / 210 + 0.6)
        inside = numpy.clip((half * 0.75 - abs(u)) / 8, 0, 1) * numpy.clip((520 - abs(v)) / 14, 0, 1) * (abs(v - 170) > 55)
        bars_ = numpy.clip(numpy.sin(v / 7.5 + 0.9 * numpy.sin(u / 30)) * 3 + 0.8, 0, 1)
        a *= (1 - 0.5 * inside * bars_ * numpy.clip(cloud(24) * 2.4 - 0.75, 0, 1))[..., None]
    if ring:
        ox, oy, rad = W * 0.66, H * 0.3, 150
        d = numpy.hypot(x - ox, (y - oy))
        line = numpy.exp(-(((d - rad) / 5) ** 2)) * (0.45 + 0.55 * numpy.clip(cloud(7) * 2 - 0.4, 0, 1)) + 0.12 * (d < rad)
        a *= 1 - line[..., None] * numpy.array([0.35, 0.55, 0.75])
    if wet:  # water that dried leaves a brown line where it stopped
        level = cloud(4) * 0.7 + cloud(11) * 0.3
        inside = numpy.clip((level - 0.5) * 14, 0, 1)
        line = numpy.exp(-(((level - 0.5) / 0.012) ** 2))
        a *= 1 - (0.13 * inside + 0.24 * line)[..., None] * numpy.array([0.75, 1.0, 1.35])
    if burnt:
        edge = numpy.minimum(numpy.minimum(x, W - x) * 1.0, numpy.minimum((H - y) * 0.8, y * 3.0)) + 190 * (cloud(6) * 0.6 + cloud(20) * 0.4) - 130
        brown = numpy.clip(1 - edge / 150, 0, 1)
        black = numpy.clip(1 - edge / 34, 0, 1)
        a *= 1 - brown[..., None] ** 1.6 * numpy.array([0.42, 0.62, 0.82])
        a = a * (1 - black[..., None]) + black[..., None] * numpy.array([0.035, 0.032, 0.03])
    return Image.fromarray((numpy.clip(a, 0, 1) * 255 + 0.5).astype("uint8"))


def shine_through(i, seed):
    """The back of a printed page: the print is there, mirrored and pale."""
    ghost = i.transpose(Image.FLIP_LEFT_RIGHT).filter(ImageFilter.GaussianBlur(2.2))
    return worn(Image.blend(Image.new("RGB", i.size, (231, 229, 223)), ghost, 0.10), seed, 0.6)


def pages():
    a, b = letter(1, 0, (30, 44, 84)), letter(2, 1, (110, 36, 44))
    t = table(3)
    return {"letter": worn(a, 1, 0.45), "letter2": worn(b, 2, 0.8, wet=True), "table": worn(t, 3, 0.4), "invoice": worn(invoice(4), 4, 0.6, print_=True), "bars": worn(bars(5), 5, 0.35),
            "plan": worn(plan(6), 6, 0.4), "form": worn(form(7), 7, 0.5), "coffee": worn(letter(8, 3, (20, 80, 84)), 8, 0.4, ring=True), "news": worn(news(9), 9, 0.7),
            "yellow": worn(form(10, (228, 206, 122), (90, 60, 40)), 10, 0.4), "pink": worn(invoice(11, (221, 172, 170), (110, 60, 90)), 11, 0.4), "stamped": worn(table(12), 12, 1.0, print_=True, wet=True),
            "burnt": worn(letter(13, 4, (30, 90, 60)), 13, 0.8, burnt=True), "blank": shine_through(a, 14), "blank2": shine_through(t, 15), "envelopes": worn(envelopes(16), 16, 0.5),
            "legal": worn(legal(17), 17, 0.4), "curve": worn(curve(18), 18, 0.4), "mail": worn(mail(19), 19, 0.6, wet=True), "flyer": worn(flyer(20), 20, 0.5)}


def creases():
    """Heights in cm for every cell, as a normal map: two folds of a letter, and the fine net of a sheet that somebody crushed."""
    cw, ch = SIZE // COLUMNS, SIZE // ROWS
    r = numpy.random.default_rng(5)
    high = numpy.zeros((SIZE, SIZE), numpy.float32)
    cm = 27.94 / ch
    y, x = numpy.mgrid[0:ch, 0 : SIZE // COLUMNS + 1].astype(numpy.float32) * cm
    for n in range(COLUMNS * ROWS):
        z = numpy.zeros_like(x)
        crushed = n % 3 == 1
        for _ in range(26 if crushed else 5):
            t = r.uniform(0, math.pi)
            d = (x - r.uniform(0, 21)) * math.cos(t) + (y - r.uniform(0, 27)) * math.sin(t)
            along = -(x - r.uniform(0, 21)) * math.sin(t) + (y - r.uniform(0, 27)) * math.cos(t)
            z += r.uniform(0.02, 0.07) * (0.6 if crushed else 0.25) * numpy.maximum(0, 1 - abs(d) / r.uniform(1.0, 3.5)) * r.choice([-1, 1]) / (1 + numpy.exp((abs(along) - r.uniform(3, 14)) * 2))
        if n % 2 == 0:
            for fold in (9.3, 18.6):
                z += (0.05 if fold < 10 else -0.05) * numpy.maximum(0, 1 - abs(y - fold) / 1.2)
        left = n % COLUMNS * SIZE // COLUMNS
        top = n // COLUMNS * ch
        wide = (n % COLUMNS + 1) * SIZE // COLUMNS - left
        high[top : top + ch, left : left + wide] = z[:, :wide]
    gy, gx = numpy.gradient(high, cm)
    normal = numpy.stack([-gx, gy, numpy.ones_like(high)], -1)
    normal /= numpy.linalg.norm(normal, axis=-1, keepdims=True)
    return Image.fromarray(((normal * 0.5 + 0.5) * 255 + 0.5).astype("uint8"))


# Packaging: name to (x0, y0, x1, y1) in shares of the picture, y downwards.
PARTS = {"cup": (0.0, 0.0, 0.5, 0.25), "cup2": (0.5, 0.0, 1.0, 0.25), "can": (0.0, 0.25, 0.375, 0.5), "can2": (0.375, 0.25, 0.75, 0.5), "napkin": (0.75, 0.25, 1.0, 0.5),
         "wrap": (0.0, 0.5, 0.25, 0.75), "chips": (0.25, 0.5, 0.5, 0.75), "carton": (0.5, 0.5, 1.0, 0.875), "tray": (0.0, 0.75, 0.25, 1.0), "label": (0.25, 0.75, 0.5, 0.875),
         "tobacco": (0.25, 0.875, 0.5, 1.0), "butt": (0.5, 0.875, 0.625, 1.0), "leaf": (0.625, 0.875, 0.75, 1.0), "plane": (0.75, 0.875, 0.875, 1.0), "plane2": (0.875, 0.875, 1.0, 1.0)}


def packaging(size=1024):
    k = size * 2
    sheet = Image.new("RGB", (k, k), (200, 200, 196))
    r = random.Random(3)

    def part(name, colour):
        x0, y0, x1, y1 = (int(v * k) for v in PARTS[name])
        i = Image.new("RGB", (x1 - x0, y1 - y0), colour)
        return i, ImageDraw.Draw(i), (x0, y0)

    def words(d, x, y, text, face, size_, ink):
        f = font(face, size_)
        d.text((x - d.textlength(text, font=f) / 2, y), text, font=f, fill=ink)

    i, d, at = part("cup", (38, 74, 122))  # the paper cup of every coffee cart, with a pattern of our own
    d.rectangle((0, 0, i.width, 60), fill=(226, 220, 204))
    d.rectangle((0, i.height - 56, i.width, i.height), fill=(226, 220, 204))
    for n in range(0, i.width, 64):
        d.polygon([(n, 60), (n + 32, 96), (n + 64, 60)], fill=(226, 220, 204))
        d.polygon([(n, i.height - 56), (n + 32, i.height - 92), (n + 64, i.height - 56)], fill=(178, 122, 52))
    for n in range(2):
        words(d, i.width * (0.25 + 0.5 * n), 150, "GOOD MORNING", "bookb", 58, (232, 206, 140))
        words(d, i.width * (0.25 + 0.5 * n), 230, "to our street", "bookbi", 48, (226, 220, 204))
        d.ellipse((i.width * (0.25 + 0.5 * n) - 34, 316, i.width * (0.25 + 0.5 * n) + 34, 384), fill=(178, 122, 52))
    sheet.paste(i, at)
    i, d, at = part("cup2", (232, 229, 222))
    d.rectangle((0, 150, i.width, i.height - 70), fill=(120, 84, 58))  # the sleeve of corrugated card
    for x in range(0, i.width, 9):
        d.line((x, 150, x, i.height - 70), fill=(106, 73, 50), width=3)
    for n in range(2):
        words(d, i.width * (0.25 + 0.5 * n), 220, "Fennel & Rye", "bookb", 74, (38, 30, 26))
    sheet.paste(i, at)
    for name, base, ink, text in (("can", (176, 28, 34), (232, 232, 228), "BLINK"), ("can2", (24, 96, 70), (240, 214, 90), "Lime No. 4")):
        i, d, at = part(name, base)
        for n in range(2):
            x = i.width * (0.25 + 0.5 * n)
            d.polygon([(x - 160, i.height), (x - 60, 0), (x + 10, 0), (x - 90, i.height)], fill=tuple(int(c * 0.72) for c in base))
            words(d, x, 170, text, "sansb", 78 if name == "can" else 62, ink)
            words(d, x, 290, "12 fl oz", "sans", 30, ink)
        sheet.paste(i, at)
    i, d, at = part("napkin", (223, 219, 209))
    for n in range(26):
        d.ellipse([v + r.uniform(-3, 3) for v in (30 + n * 17, 26, 38 + n * 17, 34)], fill=(203, 199, 188))
    d.ellipse((190, 210, 330, 320), fill=(196, 150, 84))
    d.ellipse((290, 330, 350, 372), fill=(172, 66, 40))
    sheet.paste(i.filter(ImageFilter.GaussianBlur(3)), at)
    i, d, at = part("wrap", (224, 218, 200))
    for x in range(0, i.width, 64):
        for y in range(0, i.height, 64):
            if (x + y) // 64 % 2:
                d.rectangle((x, y, x + 64, y + 64), fill=(186, 44, 36))
    sheet.paste(i, at)
    i, d, at = part("chips", (228, 172, 34))
    d.ellipse((60, 130, 452, 380), fill=(168, 34, 30))
    words(d, i.width / 2, 190, "KRISP", "sansb", 120, (240, 232, 206))
    d.rectangle((0, 0, i.width, 34), fill=(196, 196, 196))
    d.rectangle((0, i.height - 34, i.width, i.height), fill=(196, 196, 196))
    sheet.paste(i, at)
    i, d, at = part("carton", (158, 122, 84))
    for y in range(0, i.height, 6):
        d.line((0, y, i.width, y), fill=(153, 117, 80), width=2)
    words(d, i.width * 0.5, 120, "BRIGHTWATER", "sansb", 96, (70, 48, 34))
    words(d, i.width * 0.5, 236, "THIS SIDE UP", "sansb", 54, (70, 48, 34))
    for x in (0.2, 0.8):
        x *= i.width
        d.polygon([(x - 40, 430), (x, 360), (x + 40, 430)], fill=(70, 48, 34))
        d.rectangle((x - 15, 430, x + 15, 520), fill=(70, 48, 34))
    d.rectangle((0, 610, i.width, 690), fill=(176, 148, 108))  # brown tape
    sheet.paste(i, at)
    i, d, at = part("tray", (226, 222, 212))
    for x in range(0, i.width, 44):
        for y in range(0, i.height, 44):
            if (x + y) // 44 % 2:
                d.rectangle((x, y, x + 44, y + 44), fill=(60, 104, 150))
    d.ellipse((160, 200, 380, 320), fill=(196, 146, 30))
    sheet.paste(i, at)
    i, d, at = part("label", (222, 232, 238))
    d.rectangle((0, 150, i.width, 256), fill=(40, 110, 170))
    words(d, i.width / 2, 40, "Catskill Drop", "bookb", 72, (24, 70, 120))
    sheet.paste(i, at)
    i, d, at = part("tobacco", (212, 208, 198))
    d.rectangle((0, 0, i.width, 96), fill=(120, 26, 30))
    words(d, i.width / 2, 130, "Ashford", "bookb", 80, (40, 34, 34))
    sheet.paste(i, at)
    i, d, at = part("butt", (222, 218, 208))
    d.rectangle((0, 0, i.width, 110), fill=(190, 128, 66))
    d.rectangle((0, 226, i.width, 256), fill=(60, 56, 54))
    sheet.paste(i, at)
    i, d, at = part("leaf", (168, 138, 44))
    for y in range(0, 256, 22):
        d.line((128, y, 0, y - 60), fill=(142, 112, 34), width=4)
        d.line((128, y, 256, y - 60), fill=(142, 112, 34), width=4)
    d.line((128, 0, 128, 256), fill=(120, 92, 34), width=9)
    sheet.paste(i, at)
    for name, colour, vein in (("plane", (134, 98, 58), (92, 64, 38)), ("plane2", (166, 140, 78), (120, 94, 50))):  # leaves of the plane trees
        i, d, at = part(name, colour)
        for _ in range(500):
            x, y, q = r.randrange(256), r.randrange(256), r.randrange(3, 16)
            shade = r.uniform(0.80, 1.14)
            d.ellipse((x, y, x + q, y + q), fill=tuple(int(min(255, c * shade)) for c in colour))
        i = i.filter(ImageFilter.GaussianBlur(3))
        d = ImageDraw.Draw(i)
        for t in (-2.2, -1.1, 0, 1.1, 2.2):
            x, y = 128 + 128 * math.sin(t), 150 - 140 * math.cos(t)
            d.line((128, 196, x, y), fill=vein, width=6)
            for far in (0.4, 0.6, 0.8):
                mx, my = 128 + (x - 128) * far, 196 + (y - 196) * far
                for side in (-0.7, 0.7):
                    d.line((mx, my, mx + 34 * math.sin(t + side), my - 34 * math.cos(t + side)), fill=vein, width=3)
        sheet.paste(i, at)
    a = numpy.asarray(sheet.resize((size, size), Image.LANCZOS), numpy.float32) / 255
    g = numpy.random.default_rng(8)
    cloud = sum(numpy.asarray(Image.fromarray((g.random((c, c)) * 255).astype("uint8")).resize((size, size), Image.BICUBIC), numpy.float32) / 255 * w for c, w in ((14, 0.5), (50, 0.3), (180, 0.2)))
    a *= (1 - 0.35 * numpy.clip(cloud * 3.2 - 1.8, 0, 1))[..., None]
    return Image.fromarray((numpy.clip(a, 0, 1) * 255 + 0.5).astype("uint8"))


def screen():
    """The lit screen of a lost phone: somebody has been calling. The glass is cracked."""
    w, h, r = 480, 1024, random.Random(6)
    i = Image.new("RGB", (w, h))
    d = ImageDraw.Draw(i)
    for y in range(h):
        k = y / h
        d.line((0, y, w, y), fill=(int(24 + 60 * k), int(44 + 46 * k), int(86 + 30 * k)))

    def middle(y, text, face, size, ink=(245, 247, 250)):
        f = font(face, size)
        d.text(((w - d.textlength(text, font=f)) / 2, y), text, font=f, fill=ink)
    middle(120, "9:47", "sans", 138)
    middle(276, "Tuesday, October 14", "sans", 30)
    for n, (who, what) in enumerate((("Mom", "Missed call (14)"), ("Mom", "Where are you? Please call"), ("Daniel", "are you out??"), ("Work", "Leave the building now"))):
        y = 400 + n * 118
        d.rounded_rectangle((26, y, w - 26, y + 102), 24, fill=(214, 220, 230))
        d.ellipse((46, y + 28, 92, y + 74), fill=((200, 80, 70), (200, 80, 70), (70, 130, 190), (90, 100, 110))[n])
        d.text((110, y + 16), who, font=font("sansb", 28), fill=(20, 24, 30))
        d.text((110, y + 54), what, font=font("sans", 25), fill=(40, 46, 56))
    middle(944, "9% battery", "sans", 24, (240, 180, 170))
    d.rounded_rectangle((165, 1000, 315, 1006), 3, fill=(230, 232, 236))
    hit = (366, 170)
    for _ in range(15):  # cracks from one corner
        a, x, y = r.uniform(0, 6.28), *hit
        for _ in range(r.randrange(4, 15)):
            a += r.uniform(-0.35, 0.35)
            nx, ny = x + math.cos(a) * r.uniform(12, 46), y + math.sin(a) * r.uniform(12, 46)
            d.line((x, y, nx, ny), fill=(12, 14, 20), width=r.choice([1, 2, 2, 3]))
            d.line((x + 1.5, y + 1, nx + 1.5, ny + 1), fill=(236, 240, 246), width=1)
            x, y = nx, ny
    return i


def shopping_bag(size=512):
    """The thin white bag of every corner shop, printed in red."""
    k = size * 2
    i = Image.new("RGB", (k, k), (226, 228, 226))
    d, red = ImageDraw.Draw(i), (190, 44, 46)
    for n in range(5):
        text, f = "THANK YOU", font("sansb", 118)
        d.text(((k - d.textlength(text, font=f)) / 2, 150 + n * 122), text, font=f, fill=red)
    f = font("bookbi", 64)
    text = "for shopping on our street"
    d.text(((k - d.textlength(text, font=f)) / 2, 790), text, font=f, fill=red)
    a = numpy.asarray(i.resize((size, size), Image.LANCZOS), numpy.float32) / 255
    g = numpy.random.default_rng(12)
    cloud = sum(numpy.asarray(Image.fromarray((g.random((c, c)) * 255).astype("uint8")).resize((size, size), Image.BICUBIC), numpy.float32) / 255 * w for c, w in ((9, 0.6), (40, 0.4)))
    a *= (1 - 0.22 * numpy.clip(cloud * 2.6 - 1.2, 0, 1))[..., None]
    return Image.fromarray((numpy.clip(a, 0, 1) * 255 + 0.5).astype("uint8"))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    shopping_bag().save(OUT / "Bag_Color.jpg", quality=88, optimize=True)
    screen().save(OUT / "Screen_Color.jpg", quality=90, optimize=True)
    made = pages()
    sheet = Image.new("RGB", (SIZE, SIZE), (228, 226, 220))
    for n, name in enumerate(CELLS):
        left, right, top = n % COLUMNS * SIZE // COLUMNS, (n % COLUMNS + 1) * SIZE // COLUMNS, n // COLUMNS * SIZE // ROWS
        sheet.paste(made[name].resize((right - left, SIZE // ROWS), Image.LANCZOS), (left, top))
    sheet.save(OUT / "Pages_Color.jpg", quality=86, subsampling=0)
    creases().resize((1024, 1024), Image.LANCZOS).save(OUT / "Pages_Normal.jpg", quality=88, subsampling=0)
    packaging().save(OUT / "Packaging_Color.jpg", quality=86, subsampling=0)
    for path in sorted(OUT.glob("*.jpg")):
        print(path.name, path.stat().st_size)


if __name__ == "__main__":
    main()
