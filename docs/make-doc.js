// Generates docs/项目说明.docx from the screenshots in docs/screenshots/.
// Run: node make-doc.js
const fs = require('fs');
const path = require('path');
const {
  Document, Packer, Paragraph, TextRun, ImageRun, AlignmentType,
} = require('docx');

const SHOT_DIR = path.join(__dirname, 'screenshots');
const OUT = path.join(__dirname, '项目说明.docx');

const shots = [
  { file: '1_corridor.png', cap: '图 1 长走廊', desc: '由带直线偏置的随机游走挖出的最长走廊（本例 12 格、约 60 m）。画面可见天花板荧光灯板与灯池沿走廊等距排布，走廊尽头的灯池在指数雾中逐渐沉入黑暗，体现"无限延伸、没有出口"的后室基调。' },
  { file: '2_ramp.png', cap: '图 2 斜坡走廊', desc: '相邻格高度差（0 / 1.5 / 3 m 三层）在安全边界处生成 45° 斜坡，地板、天花板与侧墙全部封闭过渡，行走时相机高度沿坡平滑插值。该图为站在低处仰望坡道的视角。' },
  { file: '3_branch.png', cap: '图 3 分支路口', desc: '游走走廊相互交汇形成的分支路口（开放邻格 ≥ 3）。路口处不做高度变化，保证 T 字/L 字交叉处几何密闭。' },
  { file: '4_monitor_room.png', cap: '图 4 绿光机房', desc: '房间内不设顶灯，唯一的照明是桌上的 CRT 显示器——屏幕为片元着色器生成的暗绿色自发光，并作为点光源向四周投射幽绿色光，桌椅、纸页等道具均为代码生成的几何体。' },
  { file: '5_dead_end.png', cap: '图 5 黑暗死胡同', desc: '死胡同刻意不安装灯具，仅靠邻格灯池的余光与环境光照明，地面分布程序化霉斑。明亮走廊与黑洞般的胡同口形成"亮—暗"强烈对比，制造踏入前的不确定感。' },
  { file: '6_figure.png', cap: '图 6 远处人影', desc: '黑色人形剪影静立于远处死胡同尽头（逆光设计：胡同外的走廊强制布置一盏灯，使剪影衬在受光墙面上）。玩家靠近约 13 m 内它会消失，并转移到另一处远方死胡同——永远看得见、追不到。' },
  { file: '7_flicker.png', cap: '图 7 故障闪烁灯', desc: '某一盏荧光灯被标记为"故障灯"：亮度按伪随机相位出现周期性压降与短促爆闪式变暗（截图固定在压降相位）。同一随机值同时驱动灯板自发光与点光源强度，保证视觉一致。' },
  { file: '8_storage.png', cap: '图 8 储物间', desc: '第二个房间为储物间：顶部一盏明亮荧光灯，角落堆放代码生成的板条箱。与机房形成"暖光—冷绿光"两种光照氛围的对照。' },
];

function p(text, opts = {}) {
  return new Paragraph({
    spacing: { after: 120, line: 360 },
    alignment: opts.align || AlignmentType.JUSTIFIED,
    indent: opts.indent !== undefined ? opts.indent : { firstLine: 480 },
    children: [new TextRun({ text, font: '宋体', size: opts.size || 24 })],
  });
}

function h1(text) {
  return new Paragraph({
    heading: 'Heading1',
    spacing: { before: 360, after: 200 },
    children: [new TextRun({ text, font: '微软雅黑', size: 32, bold: true })],
  });
}

function h2(text) {
  return new Paragraph({
    heading: 'Heading2',
    spacing: { before: 240, after: 160 },
    children: [new TextRun({ text, font: '微软雅黑', size: 28, bold: true })],
  });
}

function caption(text) {
  return new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { before: 120, after: 120 },
    children: [new TextRun({ text, font: '宋体', size: 21, bold: true })],
  });
}

const children = [];

// ---------------- title ----------------
children.push(new Paragraph({
  alignment: AlignmentType.CENTER,
  spacing: { before: 600, after: 120 },
  children: [new TextRun({ text: 'Backrooms Lab - Level 0', font: '微软雅黑', size: 56, bold: true })],
}));
children.push(new Paragraph({
  alignment: AlignmentType.CENTER,
  spacing: { after: 120 },
  children: [new TextRun({ text: '第一人称低恐后室场景 · 项目说明文档', font: '微软雅黑', size: 32 })],
}));
children.push(new Paragraph({
  alignment: AlignmentType.CENTER,
  spacing: { after: 480 },
  children: [new TextRun({ text: '技术栈：C++ / OpenGL 3.3 Core / GLFW / GLAD / GLM · 全程序化生成', font: '宋体', size: 24 })],
}));

// ---------------- 一、概述 ----------------
children.push(h1('一、项目概述'));
children.push(p('本项目实现了一个第一人称、可自由探索的低恐（Low Horror）后室（Backrooms）场景。程序启动时随机生成一座由走廊、斜坡与房间组成的迷宫，玩家以 WASD + 鼠标视角在其中行走。场景遵循课程硬性约束：纯 C++ 版 OpenGL 实现，不引入任何游戏引擎与资源加载库；着色器以独立 .vert / .frag 文件在运行时从磁盘读取编译；场景全部几何与纹理（墙纸、地毯、天花板方格、荧光灯亮斑、霉斑等）均由代码在运行时程序化生成，不依赖任何外部图片、模型与音频文件。'));
children.push(p('在满足全部硬性要求的基础上，项目额外实现了若干低恐氛围设计（故障闪烁灯、远处消失人影、绿光机房、黑暗死胡同、胶片颗粒与暗角等），并提供了自动截图模式与本文档用于说明设计意图。'));

// ---------------- 二、运行环境 ----------------
children.push(h1('二、运行环境与操作方法'));
children.push(h2('2.1 环境'));
children.push(p('操作系统 Windows 11，开发环境 Visual Studio 2022（v143 工具集，Debug/x64），第三方库 GLFW 3.4（CMake 编译出 glfw3.lib）、GLAD（OpenGL 3.3 Core 加载器）、GLM 0.9.8.5。'));
children.push(h2('2.2 构建与运行'));
children.push(p('打开 BackroomsLab.sln，配置 Debug/x64 直接 F5 运行；亦可在命令行运行 exe。支持参数 --seed N（固定随机种子，默认时间种子）与 --shots DIR（无头渲染 8 张截图后退出，本文档全部截图即由此模式生成）。'));
children.push(h2('2.3 操作'));
children.push(p('W/A/S/D 移动（Shift 疾跑），鼠标转视角，ESC 释放鼠标（点击窗口重新捕获），F 开关小地图。窗口标题栏每 0.25 秒刷新当前 FPS 与相机坐标 (x, y, z)。'));

// ---------------- 三、场景搭建 ----------------
children.push(h1('三、场景搭建'));
children.push(h2('3.1 迷宫生成'));
children.push(p('布局以 12×10 的网格为单位（每格 5 m）。生成器首先挖出两个 2×2 房间（其一为机房、其一为储物间），随后执行若干次"带直线偏置的随机游走"：每次游走从一个随机开放格出发，以 75% 的概率保持当前方向前进，从而挖出长直走廊，偶尔转向形成转角；不同游走相互交叉形成分支与环路。生成完成后做连通性校验（洪泛填充），若存在与主体不连通的开放区域，自动挖通 L 形通道连接。最后对开放格密度（40%~75%）、走廊数（≥6）、分支、斜坡数（≥1）做整体校验，不满足则换种子重试。'));
children.push(h2('3.2 高度与斜坡'));
children.push(p('开放格的高度按随机游走赋值为 0 / 1.5 / 3 m 三层之一，且只允许在"安全边界"（两侧相邻格均为实体的直线走廊段）上发生变化，避免斜坡与路口、拐角交互产生缝隙。相邻格高度不同时，边界处生成宽 1.5 m 的 45° 斜坡带：地板与天花板沿坡插值，坡带两端补侧墙，实现完全密闭，玩家行走其上时相机高度按所在位置平滑插值——上坡与下坡均可双向通行。'));
children.push(h2('3.3 几何构建与碰撞'));
children.push(p('所有几何均为代码生成的三角形顶点数据（一次提交进一个静态 VBO）：地板、天花板、墙体（按斜坡带自动裁剪）、斜坡带、荧光灯板（发光材质）、机房桌椅与 CRT 显示器、储物间板条箱、人影剪影等。玩家碰撞采用"圆形碰撞体 vs 实体格 AABB"的逐轴解算，行走时先尝试 X 轴位移再尝试 Z 轴位移，碰撞时沿法线推出并保留另一轴速度，实现自然贴墙滑行，保证不穿墙、不穿模。'));

// ---------------- 四、渲染技术 ----------------
children.push(h1('四、渲染技术'));
children.push(h2('4.1 程序化纹理'));
children.push(p('场景不使用任何外部贴图，所有表面纹理在片元着色器中实时计算：墙纸为双色横向条纹（两种后室经典黄色）叠加值噪声灰渍与沿墙脚的受潮暗斑；地毯以三层不同频率的值噪声混合出斑驳质感，并在死胡同处叠加深绿褐色霉斑（霉斑中心以 uniform 数组传入）；天花板为米白色方格板，以分形函数刻出细缝与积灰；荧光灯板本身即自发光材质，其亮度由所属灯具的实时闪烁值驱动。'));
children.push(h2('4.2 光照与雾'));
children.push(p('照明采用 Blinn-Phong 点光源模型，共 14+ 盏来源明确的点光源：走廊每约三格一盏荧光灯，灯板几何与点光源位置一一对应；机房 CRT 屏幕额外提供一盏绿色点光源。所有光源按距离衰减（1/(1+0.09d+0.032d²)），超距裁剪。场景叠加指数雾（fog = 1 - e^(-0.11·d)），远景逐渐消融为深褐黑色，既满足课程要求，也是低恐氛围的核心手段。'));
children.push(h2('4.3 小地图与 FPS'));
children.push(p('主渲染完成后执行第二渲染通道：以 glViewport 遮罩窗口右上角 260×260 区域，正交投影绘制俯视小地图——半透明底、墙体/开放格/房间、荧光灯亮点、玩家白色圆点与朝向线。窗口标题栏每 0.25 s 刷新 FPS 与相机坐标。'));
children.push(h2('4.4 后处理效果'));
children.push(p('在主片元着色器内实现两种轻量后处理：哈希噪声胶片颗粒（同时掩盖色带）与边缘暗角（vignette），模拟低清晰度摄像质感。'));

// ---------------- 五、低恐设计 ----------------
children.push(h1('五、低恐氛围设计（超出基本要求的内容与设计意图）'));
children.push(p('低恐（Low Horror）定位为"压抑、不安、诡异"而非惊吓：全部元素均避免突然强闪与血腥，靠环境叙事制造缓慢累积的恐惧感。各元素及设计意图如下：'));
children.push(p('1、故障闪烁荧光灯。某一盏灯被标记为故障灯：亮度按伪随机相位出现周期性的"压降"与短促的"爆闪式变暗"，同一随机值同时驱动灯板自发光与点光源强度。设计意图：后室恐怖的核心意象之一就是廉价日光灯的不稳定嗡鸣闪烁；有规律的无规律会让玩家每次经过该走廊时产生"它会不会又灭掉"的预期性焦虑，同时闪动本身提供动态视觉焦点，避免场景静态沉闷。'));
children.push(p('2、远处人影。一个纯黑的人形剪影静立于最远处黑暗死胡同的尽头，其所在走廊被强制布置一盏背光灯，使剪影衬在受光墙面上形成清晰轮廓。玩家接近到约 13 m 内时人影消失，并转移到另一处距玩家 28 m 以上的死胡同。设计意图：利用"永远看得见、永远追不到"的距离感制造最原始的不安——玩家无法确证它是什么，也无法靠近验证；消失-转移机制让"它不在这了"比"它在这"更可怕（经典的"被注视感"转写）。全程无任何突然动作或跳杀，符合低恐定位。'));
children.push(p('3、绿光机房。机房不设顶灯，唯一光源是桌上的 CRT 显示器：屏幕为暗绿色自发光材质并作为绿色点光源，整间房浸在幽绿光晕中，桌椅与纸张为代码生成的几何道具。设计意图：绿光 CRT 是世纪之交办公室的经典意象，也是大量都市怪谈的视觉锚点；冷绿色与走廊暖黄色形成强烈色温对比，让玩家进入房间的瞬间产生"闯入某个不该存在的空间"的错位感。'));
children.push(p('4、黑暗死胡同。所有死胡同刻意不安装灯具，仅靠环境光与邻格灯池余光，地面散布程序化霉斑。设计意图：明亮走廊与完全黑暗的胡同口形成"亮—暗"二元对比，黑暗本身即是最好的恐怖素材——玩家无法预知黑暗里有什么，踏入前的犹豫就是恐惧本身；霉斑则暗示潮湿、无人维护与时间流逝。'));
children.push(p('5、胶片颗粒与暗角。设计意图：模拟低端摄像机/监控画面的质感，轻微降低画面"游戏感"，让玩家下意识觉得自己在"观看一段记录"而非"参与一场游戏"，增强纪实恐怖氛围；同时颗粒噪声也消除了大块暗部的色带瑕疵。'));
children.push(p('6、黄色墙纸与暖黄基调。经典后室（Level 0）的视觉符号：老旧潮湿的黄色双色条纹墙纸、棕色地毯与米白天花板。设计意图：用高度符号化的视觉语言在数秒内建立"后室"认知，让玩家自己脑补出比场景本身更多的恐怖叙事。'));

// ---------------- 六、截图 ----------------
children.push(h1('六、场景截图'));
for (const s of shots) {
  const file = path.join(SHOT_DIR, s.file);
  if (!fs.existsSync(file)) continue;
  children.push(caption(s.cap));
  children.push(new Paragraph({
    alignment: AlignmentType.CENTER,
    spacing: { after: 120 },
    children: [new ImageRun({
      type: 'png',
      data: fs.readFileSync(file),
      transformation: { width: 620, height: 349 },
    })],
  }));
  children.push(p(s.desc, { size: 21 }));
}
children.push(p('（以上 8 张截图由 --shots 模式以固定种子 20261130 自动渲染生成，涵盖长走廊、斜坡、分支路口、机房、死胡同、人影、故障灯与储物间等不同区域与光照条件。）', { size: 21 }));

// ---------------- footer ----------------
children.push(new Paragraph({
  alignment: AlignmentType.CENTER,
  spacing: { before: 480 },
  children: [new TextRun({ text: '— 完 —', font: '宋体', size: 24 })],
}));

const doc = new Document({
  styles: {
    default: {
      document: { run: { font: '宋体', size: 24 } },
      heading1: { run: { font: '微软雅黑', size: 32, bold: true }, paragraph: { spacing: { before: 360, after: 200 }, keepNext: true } },
      heading2: { run: { font: '微软雅黑', size: 28, bold: true }, paragraph: { spacing: { before: 240, after: 160 }, keepNext: true } },
    },
  },
  sections: [{ children }],
});

Packer.toBuffer(doc).then((buf) => {
  fs.writeFileSync(OUT, buf);
  console.log('written:', OUT, buf.length, 'bytes');
});
