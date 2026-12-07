"""Regenerate the six art-production plates and their contact sheet (Python 3.10+, Pillow).

Run from any working directory. On Windows the default font is Microsoft YaHei.
Use --font and --bold-font for another CJK-capable family; SVG text remains editable.
"""
from __future__ import annotations

import argparse
import math
import os
import xml.etree.ElementTree as ET
from functools import lru_cache
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

WIDTH, HEIGHT = 1280, 720
DRAW_SCALE, OUTPUT_SCALE = 4, 3
PAPER, CARD = "#F2F1EB", "#FCFCF8"
INK, MUTED, LINE = "#152F36", "#465E64", "#BBCAC6"
TEAL, MINT, PALE = "#076961", "#B3DAD0", "#DCEBE4"
ORANGE, SAND = "#AD4726", "#F5DBBA"
BLUE = "#346587"
STEMS = (
    "Fig_01_Picatinny_Dovetail_Dimensions", "Fig_02_MLOK_WarsawRail_Specs",
    "Fig_03_AR15_StockTube_Dimensions", "Fig_04_Weapon_Origin_PrimerCenter",
    "Fig_05_Magazine_Internals_Spring_Follower", "Fig_06_LowPoly_Bevel_VertexNormals",
)
FONT_FAMILY = "Microsoft YaHei, Noto Sans CJK SC, PingFang SC, sans-serif"


@lru_cache(maxsize=128)
def font_at(path, size):
    return ImageFont.truetype(str(path), size)


class Plate:
    """Record SVG elements and draw the same primitives on a supersampled canvas."""
    def __init__(self, number, title, subtitle, fonts):
        self.fonts = fonts
        self.svg = ET.Element("svg", xmlns="http://www.w3.org/2000/svg",
                              width=str(WIDTH*OUTPUT_SCALE), height=str(HEIGHT*OUTPUT_SCALE),
                              viewBox=f"0 0 {WIDTH} {HEIGHT}", role="img", attrib={"aria-labelledby": "title desc"})
        ET.SubElement(self.svg, "title", id="title").text = title
        ET.SubElement(self.svg, "desc", id="desc").text = subtitle
        self.image = Image.new("RGB", (WIDTH*DRAW_SCALE, HEIGHT*DRAW_SCALE), PAPER)
        self.draw = ImageDraw.Draw(self.image)
        self.rect(0, 0, WIDTH, HEIGHT, PAPER)
        self.rect(0, 0, 16, HEIGHT, TEAL)
        self.text(42, 39, "TITAN EXCLUSION   /   TECHNICAL ART", 17, TEAL, True)
        self.text(1237, 39, f"3.3   /   FIG {number:02d}", 16, MUTED, True, "end")
        self.text(40, 101, title, 48, INK, True)
        self.text(43, 141, subtitle, 21, MUTED)
        self.line([(43, 162), (1237, 162)], LINE, 1)

    def rect(self, x, y, w, h, fill, edge=None, width=1):
        ET.SubElement(self.svg, "rect", x=str(x), y=str(y), width=str(w), height=str(h),
                      fill=fill, stroke=edge or "none", attrib={"stroke-width": str(width)})
        sc = DRAW_SCALE
        self.draw.rectangle((round(x*sc), round(y*sc), round((x+w)*sc), round((y+h)*sc)),
                            fill=fill, outline=edge, width=max(1, round(width*sc)))

    def line(self, points, color=INK, width=2):
        ET.SubElement(self.svg, "polyline", points=self.point_string(points), fill="none", stroke=color,
                      attrib={"stroke-width": str(width), "stroke-linejoin": "round"})
        self.draw.line(self.scaled(points), fill=color, width=round(width*DRAW_SCALE), joint="curve")

    def poly(self, points, fill, edge=INK, width=2):
        ET.SubElement(self.svg, "polygon", points=self.point_string(points), fill=fill, stroke=edge,
                      attrib={"stroke-width": str(width), "stroke-linejoin": "round"})
        coords = self.scaled(points)
        self.draw.polygon(coords, fill=fill)
        self.draw.line(coords+[coords[0]], fill=edge, width=round(width*DRAW_SCALE), joint="curve")

    @staticmethod
    def scaled(points):
        return [(round(x*DRAW_SCALE), round(y*DRAW_SCALE)) for x, y in points]

    @staticmethod
    def point_string(points):
        return " ".join(f"{x:.2f},{y:.2f}" for x, y in points)

    def dot(self, x, y, radius=5, color=TEAL):
        ET.SubElement(self.svg, "circle", cx=str(x), cy=str(y), r=str(radius), fill=color)
        self.draw.ellipse(self.scaled([(x-radius,y-radius),(x+radius,y+radius)]), fill=color)

    def text(self, x, y, value, size=20, color=INK, bold=False, align="start"):
        face = font_at(self.fonts[int(bold)], size*DRAW_SCALE)
        attrs = {"font-family": FONT_FAMILY, "font-size": str(size), "font-weight": "700" if bold else "400",
                 "text-anchor": align}
        ET.SubElement(self.svg, "text", x=str(x), y=str(y), fill=color, attrib=attrs).text = value
        anchor = {"start": "ls", "middle": "ms", "end": "rs"}[align]
        where = (x*DRAW_SCALE, y*DRAW_SCALE)
        bounds = self.draw.textbbox(where, value, font=face, anchor=anchor)
        if bounds[0]<0 or bounds[1]<0 or bounds[2]>self.image.width or bounds[3]>self.image.height:
            raise ValueError(f"Label outside plate: {value}")
        self.draw.text(where, value, font=face, fill=color, anchor=anchor)

    def dash(self, a, b, color=TEAL, width=2, on=8, gap=6):
        dx, dy = b[0]-a[0], b[1]-a[1]
        length = math.hypot(dx, dy)
        t = 0
        while t < length:
            u = min(length, t+on)
            self.line([(a[0]+dx*t/length, a[1]+dy*t/length),
                       (a[0]+dx*u/length, a[1]+dy*u/length)], color, width)
            t += on+gap

    def arrow(self, a, b, color=TEAL, width=3, head=12):
        dx, dy = b[0]-a[0], b[1]-a[1]
        length = math.hypot(dx, dy)
        ux, uy = dx/length, dy/length
        self.line([a, b], color, width)
        self.poly([b,(b[0]-head*ux-head*.42*uy,b[1]-head*uy+head*.42*ux),
                     (b[0]-head*ux+head*.42*uy,b[1]-head*uy-head*.42*ux)], color, color, 1)

    def card(self, x, y, w, h, title):
        self.rect(x, y, w, h, CARD, LINE)
        self.text(x+19, y+38, title, 23, INK, True)

    def finish(self, out, stem, action):
        self.rect(43, 629, 1194, 57, INK)
        self.text(63, 665, "验收", 21, "#C3EBDB", True)
        self.text(128, 665, action, 21, "#FFFFFF")
        ET.indent(self.svg, space="  ")
        ET.ElementTree(self.svg).write(out/(stem+".svg"), encoding="utf-8", xml_declaration=True)
        final = self.image.resize((WIDTH*OUTPUT_SCALE,HEIGHT*OUTPUT_SCALE), Image.Resampling.LANCZOS)
        final.save(out/(stem+".png"), dpi=(300,300))
        self.image.close()
        return final


def cuboid(p, x, y, w, h, depth, color=PALE):
    dx, dy = depth, -depth*.57
    p.poly([(x,y-h),(x+dx,y-h+dy),(x+w+dx,y-h+dy),(x+w,y-h)], MINT)
    p.poly([(x+w,y-h),(x+w+dx,y-h+dy),(x+w+dx,y+dy),(x+w,y)], "#92B4AD")
    p.rect(x,y-h,w,h,color,INK,2)


def cross(p, x, y, r=10):
    p.dot(x,y,r+2,CARD)
    p.line([(x-r,y),(x+r,y)], ORANGE, 2)
    p.line([(x,y-r),(x,y+r)], ORANGE, 2)
    p.dot(x,y,3,ORANGE)


def silhouette(p):
    p.card(43,184,1194,421,"共用白模基准  /  两个显示外壳")
    for x in (119,701):
        p.line([(x,465),(x+399,465)], LINE, 1)
    p.poly([(134,450),(134,383),(196,344),(241,317),(362,317),(449,381),(479,416),(479,450)], PALE)
    arc=[(724+i*3.7,450-133*math.sin(math.pi*i/100)**.78) for i in range(101)]
    p.poly(arc, SAND)
    p.dash((94,317),(1141,317),TEAL)
    p.dash((94,450),(1141,450),MUTED)
    p.text(1166,321,"顶",16,TEAL)
    p.text(1166,455,"底",16,MUTED)
    for x in (302,909):
        cross(p,x,450)
        p.line([(x,463),(x,486)],ORANGE)
    p.text(302,524,"折面款",26,INK,True,"middle")
    p.text(909,524,"圆弧款",26,INK,True,"middle")
    p.text(302,560,"平顶高光连续；转折处可读",20,MUTED,False,"middle")
    p.text(909,560,"弧顶与基准齐平；脚点落在底线",20,MUTED,False,"middle")
    return "固定正交相机，在同一画面切换两个外观版本，检查顶线与脚点。"


def sockets(p):
    p.card(43,184,724,421,"显示件的挂点与局部方向")
    cuboid(p,123,456,341,59,108)
    cuboid(p,257,329,90,46,38,SAND)
    p.dash((314,334),(314,397),ORANGE)
    cross(p,314,398)
    p.arrow((484,415),(570,415),TEAL)
    p.text(582,422,"+X",18,TEAL,True)
    p.arrow((484,415),(484,339),BLUE)
    p.text(475,328,"+Z",18,BLUE,True)
    p.text(72,525,"橙色十字 = 父级挂点",21,ORANGE,True)
    p.text(72,564,"切换外观后，组件沿用同一个局部坐标系。",19,MUTED)
    p.card(787,184,450,421,"在 DCC 大纲中核对父子关系")
    p.text(829,294,"DisplayRoot",26,INK,True)
    p.line([(844,311),(844,365),(880,365)],TEAL,3)
    p.text(897,374,"Anchor",23,TEAL,True)
    p.line([(913,390),(913,432),(947,432)],TEAL,3)
    p.text(962,440,"VisualMesh",22,INK,True)
    p.line([(817,477),(1208,477)],LINE,1)
    p.text(818,519,"检查父级、枢轴与导出后的朝向。",19,MUTED)
    p.text(818,554,"同一挂点逐件替换外观做对照。",19,MUTED)
    return "播放父级平移和旋转；子件应跟随，且不会产生额外翻转。"


def travel(p):
    p.card(43,184,1194,421,"两张关键姿态  /  虚构扫描器遮光罩")
    for x,shift,title in ((124,0,"收起"),(731,77,"展开")):
        cuboid(p,x,442,192,84,45)
        cuboid(p,x+140+shift,419,102,47,27,SAND)
        if shift:
            ghost = [(x+140,372),(x+242,372),(x+242,419),(x+140,419),(x+140,372)]
            for a,b in zip(ghost,ghost[1:]):
                p.dash(a,b,ORANGE,1.5,6,5)
        cross(p,x+70,443)
        p.dash((x+52,470),(x+333,470),MUTED)
        p.text(x+3,532,title,27,INK,True)
        p.text(x+3,569,"固定件",19,TEAL)
        p.rect(x+80,553,22,16,SAND,ORANGE)
        p.text(x+113,569,"活动显示件",19,ORANGE)
    p.arrow((514,386),(622,386),ORANGE,4)
    p.text(564,358,"姿态切换",19,ORANGE,True,"middle")
    return "叠加首帧与末帧；逐帧检查中途的穿面、遮挡和轮廓跳变。"


def origin(p):
    p.card(43,184,772,421,"用展示托盘演示资产坐标")
    cuboid(p,178,439,268,56,121)
    cuboid(p,220,370,136,35,51,SAND)
    pivot=(178,439)
    p.arrow(pivot,(518,439),TEAL,4)
    p.arrow(pivot,(91,489),ORANGE,4)
    p.arrow(pivot,(178,269),BLUE,4)
    cross(p,*pivot)
    p.text(538,448,"+X  前",20,TEAL,True)
    p.text(71,517,"−Y",19,ORANGE,True)
    p.text(143,254,"+Z  上",20,BLUE,True)
    p.text(197,479,"O (0, 0, 0)",23,INK,True)
    p.text(73,568,"O 取自经批准的白模锚点；托盘原点用十字标记。",19,MUTED)
    p.card(835,184,402,421,"往返检查")
    for i,(label,sub) in enumerate((("DCC 根节点","记录枢轴、父级与单位。"),("FBX 重导","检查标尺长度和轴向。"),("UE 叠图","两姿态共用同一根变换。"))):
        y=286+i*101
        p.dot(866,y-7,5,TEAL)
        p.text(887,y,label,23,INK,True)
        p.text(887,y+31,sub,18,MUTED)
    return "记录导出前后的原点与包围盒；模型在测试锚点上应保持同一姿态。"


def deform(p):
    p.card(43,184,579,421,"软线束显示网格  /  独立引导曲线")
    path=[]
    envelope=[]
    for i in range(201):
        u=i/200
        x=105+445*u
        y=404-96*math.sin(math.pi*u)
        path.append((x,y))
        envelope.append((x+9*math.cos(16*math.pi*u),y+17*math.sin(16*math.pi*u)))
    p.line(envelope,INK,4)
    for i in range(0,195,8):
        p.line(path[i:i+5],ORANGE,3)
    for i,label in [(0,"尾"),(200,"端")]:
        x,y=path[i]
        p.dot(x,y,6,ORANGE)
        p.text(x,y+44,label,19,ORANGE,True,"middle")
    p.text(67,524,"显示网格与曲线分组，曲线仅驱动动画。",19,MUTED)
    p.text(67,557,"在收缩、伸展及中间帧观察轮廓。",19,MUTED)
    p.card(642,184,595,421,"第二套 UV  /  UV1")
    x,y,w,h=706,330,465,100
    for i in range(16):
        color = "#%02x%02x%02x" % tuple(round(a+(b-a)*i/15) for a,b in zip((220,235,228),(44,127,114)))
        p.rect(x+i*w/16,y,w/16+1,h,color)
    for i in range(17):
        a=x+i*w/16
        p.line([(a,y),(a,y+h)],CARD,1)
    p.line([(x,y+h/2),(x+w,y+h/2)],CARD,1)
    p.arrow((x,y+h+22),(x+w,y+h+22),TEAL,3)
    p.text(x,484,"U = 0  尾",18,INK)
    p.text(x+w,484,"U = 1  端",18,INK,False,"end")
    p.text(667,531,"UV0 保留烘焙。UV1 的 U 沿线束单调递增。",19,MUTED)
    p.text(667,564,"用渐变材质拖动动画，检查权重是否突然翻转。",18,MUTED)
    return "单独预览 UV1 的 U 渐变；尾端两处读数应为 0 和 1，中间连续。"

def topology(p):
    p.card(43,180,589,204,"A  /  外轮廓卡三边，平面收点")
    for y in (265,285,305):
        p.line([(75,y),(197,y),(261,y),(350,285),(423,285)],TEAL,2)
        for x in (120,197,261):
            p.dot(x,y,3,TEAL)
    for x in (120,197,261):
        p.line([(x,260),(x,311)],LINE,1)
    p.dot(350,285,5,ORANGE)
    p.text(418,272,"平面",18,MUTED)
    p.text(72,354,"三条边沿高光带延伸；收点移到平坦区域。",19,MUTED)
    p.card(648,180,589,204,"B  /  遮挡阴角分硬边，UV 同步断开")
    p.poly([(685,254),(735,242),(802,262),(753,276)],PALE)
    p.poly([(753,276),(802,262),(802,300),(753,316)],MINT)
    p.line([(753,276),(802,262)],ORANGE,4)
    p.arrow((833,279),(888,279),MUTED,2,9)
    p.rect(916,250,82,48,PALE,INK,2)
    p.rect(1030,250,66,48,MINT,INK,2)
    p.line([(998,250),(998,298)],ORANGE,4)
    p.line([(1030,250),(1030,298)],ORANGE,4)
    p.text(677,354,"橙色为同一条硬边在两个 UV 岛上的边界。",19,MUTED)
    p.card(43,397,589,210,"C  /  对照高低模折边宽度")
    for y,extent,label,color in [(471,128,"高模折边",ORANGE),(526,192,"低模卡边",TEAL)]:
        p.text(71,y+7,label,19,color,True)
        p.line([(202,y),(202+extent,y)],color,4)
        for x in (202,202+extent):
            p.line([(x,y-9),(x,y+9)],color,2)
    p.line([(451,463),(529,463),(554,488),(554,548)],ORANGE,3)
    p.line([(451,463),(511,463),(554,506),(554,548)],TEAL,2)
    p.text(72,581,"同截面、同投影测量。低模卡边宽度 ≥ 高模折边宽度。",18,MUTED)
    p.card(648,397,589,210,"D  /  校准平面上的自定义点法线")
    for start,slants in [(690,(-13,-5,6,14)),(984,(0,0,0,0))]:
        p.rect(start,514,176,15,PALE,INK)
        if start == 690:
            for col in range(172):
                value = 159+round(62*math.sin(math.pi*col/171))
                color = f"#{value-15:02x}{value:02x}{value-4:02x}"
                p.line([(start+2+col,516),(start+2+col,527)],color,1)
        for i,slant in enumerate(slants):
            x=start+15+i*46
            p.arrow((x,512),(x+slant,463),BLUE,2,8)
            p.dot(x,513,3,INK)
    p.text(774,559,"校准前",17,MUTED,False,"middle")
    p.text(1070,559,"对齐参考平面",17,TEAL,False,"middle")
    p.text(677,589,"蓝箭头为顶点法线；转折带另按曲率处理。",18,MUTED)
    return "先用无光模式验剪影，再用掠射高光检查平面；导入 UE 后重看法线与接缝。"


PLATES = (
    ("轮廓变体与公共基准", "以显示外壳为例，在正交视图比较折面顶和圆弧顶的高度。", silhouette),
    ("配件外观与挂点层级", "用虚构扫描模块检视父子关系、局部枢轴及换件后的朝向。", sockets),
    ("伸缩外观的动画包络", "同一虚构外壳的收起与展开姿态。固定基座用青色，活动件用赭色。", travel),
    ("资产原点与导入轴向", "在白模上保存显示锚点，检查 DCC、FBX 与 UE 的坐标往返。", origin),
    ("形变网格、曲线与第二套 UV", "以可伸展扫描器线束演示参数化动画。橙色引导线与可渲染网格独立。", deform),
    ("游戏低模的边线与法线", "按可见性分配几何；用同一机位对比剪影、高光带与接缝。", topology),
)


def find_font(override, bold):
    if override:
        if override.is_file():
            return override
        raise FileNotFoundError(override)
    folder = Path(os.environ.get("WINDIR", "C:/Windows"))/"Fonts"
    candidates = [folder/("msyhbd.ttc" if bold else "msyh.ttc"),
                  Path("/usr/share/fonts/opentype/noto")/("NotoSansCJK-Bold.ttc" if bold else "NotoSansCJK-Regular.ttc"),
                  Path("/System/Library/Fonts/PingFang.ttc")]
    for path in candidates:
        if path.is_file():
            return path
    raise SystemExit("Set --font and --bold-font to readable CJK fonts.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=Path(__file__).resolve().parent/"Images")
    parser.add_argument("--font", type=Path)
    parser.add_argument("--bold-font", type=Path)
    args = parser.parse_args()
    fonts = (find_font(args.font,False),find_font(args.bold_font or args.font,True))
    args.output.mkdir(parents=True, exist_ok=True)
    tile_w,tile_h,gap = 960,540,16
    preview = Image.new("RGB",(tile_w*2+gap*3,tile_h*3+gap*4),"#D6DEDA")
    for i, (stem,(title,subtitle,build)) in enumerate(zip(STEMS,PLATES)):
        plate=Plate(i+1,title,subtitle,fonts)
        caption=build(plate)
        image=plate.finish(args.output,stem,caption)
        thumb=image.resize((tile_w,tile_h),Image.Resampling.LANCZOS)
        preview.paste(thumb,(gap+i%2*(tile_w+gap),gap+i//2*(tile_h+gap)))
        image.close()
        thumb.close()
    preview.save(args.output/"TA_3_3_Figures_Preview.png")
    print(f"6 SVGs, 6 PNGs ({WIDTH*OUTPUT_SCALE} x {HEIGHT*OUTPUT_SCALE}), and contact sheet in {args.output}")


if __name__ == "__main__":
    main()
