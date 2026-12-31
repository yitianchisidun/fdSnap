"""Compare two offline readers on identical, newly sampled full UI scenes.
Run with Python and Pillow on Windows. No desktop capture, files or network.
Report exact strings including punctuation, ignoring spaces, and separately report
character error. An empty or invalid response is a failed example.
"""
import argparse
import collections
import os
import random
import secrets
import statistics
import struct
import subprocess
import time
import uuid
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


def distance(a, b):
    costs = list(range(len(b) + 1))
    for i, u in enumerate(a, 1):
        prev, costs = costs, [i]
        for j, v in enumerate(b, 1):
            costs.append(min(costs[-1]+1, prev[j]+1, prev[j-1]+(u != v)))
    return costs[-1]


def font(name, size):
    return ImageFont.truetype(str(Path(os.environ['WINDIR']) / 'Fonts' / name), size)


def generate(seed, count, novel=False):
    rng = random.Random(seed)
    for i in range(count):
        size = rng.choice((12, 13, 14, 15, 17, 19))
        dark = i % 4 in (1, 2)
        paper = (37, 40, 44) if dark else (243, 244, 248)
        ink = (238, 240, 243) if dark else (29, 32, 36)
        dim = rng.randrange(111, 164)
        face = ('msyh.ttc', 'Deng.ttf', 'simsun.ttc', 'simhei.ttf')[i % 4]
        if novel:
            face = ('msyhl.ttc', 'Dengb.ttf', 'simfang.ttf', 'msyhbd.ttc')[i % 4]
        text = font(face, size)
        x, y = rng.randrange(60, 96), rng.randrange(10, 32)
        im = Image.new('RGB', (rng.randrange(440, 585), 110), paper)
        g = ImageDraw.Draw(im)
        g.rounded_rectangle((x-53, y, x-12, y+size*2+9), 7, fill=(47, 123, 205))
        g.ellipse((x-44, y+7, x-24, y+27), fill=paper)
        title = rng.choice(('物流进度更新', '预约提醒', '文档共享通知', '离线备份', '账单已生成'))
        body = '{}: {} {}'.format(rng.choice(('Photo Sync', 'File Hub', 'Project Box', 'Data Lab')),
                                  rng.choice(('同步完成', '资料已上传', '下载进度', '收到附件')),
                                  rng.randrange(12, 9300))
        if novel:
            title = rng.choice(('任务排队中', '图像处理完成', '课程时间变更', '待办事项'))
            body = '{} {} {}'.format(rng.choice(('Light Mode', 'Print Queue', 'Office Desk')),
                                      rng.randrange(100, 10000), rng.choice(('张照片', '项记录', '条新消息')))
        y2 = y + size + 9
        g.text((x, y), title, font=text, fill=ink, anchor='lt')
        g.text((x, y2), body, font=text, fill=(dim, dim, dim+6), anchor='lt')
        if rng.randrange(2):
            wash = ImageDraw.Draw(im, 'RGBA')
            wash.rectangle((x, y2-1, x+rng.randrange(31, 90), y2+size),
                           fill=(88, 129, 177, rng.randrange(36, 83)))
        yield 'card/'+face, im, [(x, y, title), (x, y2, body)]

        mono = ('consola.ttf', 'cour.ttf')[i % 2]
        if novel:
            mono = ('consolab.ttf', 'courbd.ttf')[i % 2]
        code = font(mono, size)
        x = rng.randrange(109, 195)
        im = Image.new('RGB', (x+630, 260), paper)
        g = ImageDraw.Draw(im)
        g.line((x-20, 0, x-20, im.height), fill=ink)
        for j in range(8):
            g.text((8, 5+j*30), str(rng.randrange(10000)), fill=ink, font=code, anchor='lt')
        rows = []
        for j, field in enumerate(rng.sample(('client', 'batch', 'task', 'server', 'group', 'volume'), 3)):
            if novel:
                field = rng.choice(('rack', 'node', 'unit', 'channel')) + '_' + str(rng.randrange(100))
            key = '"{}": '.format(field)
            value = '"{}",'.format(uuid.UUID(int=rng.getrandbits(128), version=4))
            y = 111 + j * (size + 8)
            g.text((x, y), key+value, font=code, fill=ink, anchor='lt')
            rows.append((x, y, key+value))
        yield 'code/'+mono, im, rows


def read(exe, im):
    data = struct.pack('<ii', *im.size)+im.tobytes('raw', 'BGRX')
    start = time.perf_counter()
    out = subprocess.run([exe], input=data, capture_output=True, timeout=15)
    ms = (time.perf_counter()-start)*1000
    if out.returncode not in (0, 3):
        raise RuntimeError('reader exit {}'.format(out.returncode))
    buf, pos, words = out.stdout, 0, []
    while pos < len(buf):
        x, y, w, h, row, n = struct.unpack_from('<6i', buf, pos)
        pos += 24
        if not (0 < n <= 256 and 0 <= x < x+w <= im.width and 0 <= y < y+h <= im.height):
            raise ValueError('invalid OCR box')
        text = buf[pos:pos+2*n].decode('utf-16le')
        words.append((x, y, w, h, row, text))
        pos += 2*n
    return words, ms


def score(words, rows):
    # Preserve reader order. Report the transcription without whitespace
    # separately from visual coverage. Whitespace insertion belongs to the
    # native range tests and cannot be inferred from this binary protocol.
    for j, (x, y, expected) in enumerate(rows):
        parts = [w for w in words if w[0]+w[2]/2 >= x-2 and
                 min(range(len(rows)), key=lambda k: abs(rows[k][1]+6-w[1]-w[3]/2)) == j]
        actual = ''.join(p[-1] for p in parts).replace(' ', '')
        ref = expected.replace(' ', '')
        yield (ref, actual, len(set(t[4] for t in parts)) == 1)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('readers', nargs='+')
    ap.add_argument('--seed', type=int, default=secrets.randbits(31))
    ap.add_argument('--count', type=int, default=12)
    ap.add_argument('--novel', action='store_true', help='alternate layouts, words and typefaces')
    ap.add_argument('--errors', action='store_true')
    args = ap.parse_args()
    print('seed', args.seed, 'count', args.count, flush=True)
    times = collections.defaultdict(list)
    totals = collections.defaultdict(list)
    for i, (kind, im, rows) in enumerate(generate(args.seed, args.count, args.novel)):
        for exe in (args.readers if (i//2)%2 == 0 else reversed(args.readers)):
            words, ms = read(exe, im)
            times[exe].append(ms)
            for ref, got, intact in score(words, rows):
                if args.errors and ref != got:
                    print(i, kind, exe, ref, '->', got)
                stat = (int(ref == got and intact), len(ref), distance(ref, got), int(not got))
                totals[exe, kind].append(stat)
                totals[exe, 'all'].append(stat)
    for (exe, kind), values in sorted(totals.items()):
        exact, chars, edits, misses = map(sum, zip(*values))
        print(exe, kind, 'exact', exact, '/', len(values), 'empty', misses,
              'CER {:.2%}'.format(edits/chars))
    for exe, values in times.items():
        print(exe, 'median ms', round(statistics.median(values)), 'p95 ms',
              round(sorted(values)[int(.95*(len(values)-1))]))


if __name__ == '__main__':
    main()