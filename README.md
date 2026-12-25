# 个人拼音 · ibus-personal-pinyin

为 Ubuntu GNOME 做的本地拼音输入法。给单键、简拼和全拼分别排序，同一个读音可以有不同的首选字。基于 [ibus-libpinyin 1.15.7](https://github.com/libpinyin/ibus-libpinyin/tree/1.15.7)。

## 编译与试用

在 Ubuntu 24.04 x86_64、GNOME、IBus 和 libpinyin 2.8.1 上构建测试。构建脚本使用该版本的库路径和 ABI。

```bash
sudo apt install ibus-libpinyin libibus-1.0-dev libpinyin15-dev libsqlite3-dev libopencc-dev libglib2.0-dev pkg-config g++ python3-gi
bash build.sh
./personal-pinyin --version
```

在一个终端运行 `./personal-pinyin`，另一个终端运行 `ibus engine personal-pinyin` 即可临时测试。试完先用 `ibus engine libpinyin` 切回智能拼音，再退出测试程序。已安装时请勿同时运行两份。

## 安装到当前用户

`bash install.sh` 会注册组件并重启当前用户的 IBus，输入会短暂中断。然后在 GNOME 键盘设置中添加“个人拼音”。用 `bash install.sh --default` 可同时设为登录默认输入源。原有输入源保留。安装脚本面向标准 Ubuntu GNOME 配置，会设置用户级 IBUS_COMPONENT_PATH，已有自定义组件路径时请先合并配置。

安装目录为 `~/.local/opt/personal-pinyin`。要还原，先从 GNOME 的输入源移除个人拼音，移走以下两个文件，然后执行 `systemctl --user daemon-reload`、`ibus write-cache` 和 `systemctl --user restart org.freedesktop.IBus.session.GNOME.service`。

- `~/.config/autostart/personal-pinyin.desktop`
- `~/.config/systemd/user/org.freedesktop.IBus.session.GNOME.service.d/50-personal-pinyin.conf`

## 设置候选顺序

配置文件放在 `~/.config/personal-pinyin/`，UTF-8 编码，用 Tab 分列，修改后重启引擎。所有文件都是可选的。

| 文件 | 列 | 用途 |
|---|---|---|
| pins.tsv | 键串、候选一、候选二…… | 手动置顶 |
| abbr.tsv | 简码、词、正整数次数 | 简拼独立计数 |
| personal.tsv | 无声调连续全拼、词、正整数次数 | 全拼计数和单字首字母回退 |

例如在 pins.tsv 中加入下面两行，输入 `d` 和 `di` 会得到不同的首选。每个简码只写一行。候选词内不能有空格。

```text
d	的	地
di	第	低
```

简码完全匹配时才调整候选。手动置顶优先，简拼至少三次参与排序，多字母简码与已有全拼冲突时全拼优先。单键按简拼记录和单字读音补足前五项。词频表为静态快照，直接插入的候选不自动回写统计。桌面拼音偏好与智能拼音共享，学习数据独立存放在 `~/.cache/ibus/personal-pinyin`。本仓库不包含用户词库、聊天内容或第三方输入法数据库。请勿将自己的配置目录提交到仓库。

## 时间简码

中文模式下输入简码后用空格确认，按主键盘数字可选后续格式。使用本机时区，确认时刷新。

| 输入 | 内容 |
|---|---|
| sj | 本地日期时间、Unix 秒、时分秒 |
| sjc | Unix 秒、Unix 毫秒、本地日期时间 |
| rq 或 jtrq | 今天日期、中文日期 |
| xq | 星期 |
| mtrq 或 ztrq | 明天或昨天日期 |
| hms | 时分秒 |
| wjsj | 文件名格式 YYYYMMDD_HHMMSS |

## 来源和许可

GPL-3.0-or-later，详见 LICENSE 和 AUTHORS。保留上游源文件中的版权声明。2026-12-25 修改了组件标识、学习目录、候选排序和时间快捷输入。此构建依赖系统提供的 ibus-libpinyin 数据，不启用云输入或 Lua 扩展。仓库只包含引擎源码及配套脚本。

## 测试

在图形桌面中运行 `bash smoke-test.sh`，使用临时目录、独立 IBus 总线和合成示例验证单键、全拼、简拼和时间上屏。需要 dbus-run-session。

## 平翘舌

全拼严格区分 z/zh、c/ch、s/sh。单独输入声母时允许简拼匹配翘舌音。若同一串中既有完整拼写又有同组简拼，优先保证完整音节准确，避免 libpinyin 在整串范围混用同一组声母。
