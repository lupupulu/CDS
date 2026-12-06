#!/usr/bin/env python3
"""把 Doxygen XML 整理成“一个头文件一页”的 HTML，并写出 CHM 工程文件。

用法：
    gen_docs.py --xml build/docgen/xml --out docs --notes tools/docgen/notes.toml \
        confc.h darray.h input.h rbtree.h

输出：
    <out>/html/index.html        概览
    <out>/html/<header>.html     每个 .h 一个页面（函数、结构体、枚举、宏都在里面）
    <out>/html/style.css
    <out>/cds.hhp                仅 chmcmd 使用
    <out>/toc.hhc                仅 chmcmd 使用
    <out>/cds.hhk                仅 chmcmd 使用（关键字索引）

Doxygen 只负责解析源码和注释；页面结构、分组和样式都在这里控制。
"""

import argparse
import html
import re
import sys
import tomllib
import xml.etree.ElementTree as ET
from pathlib import Path

# 页面的分组顺序。prefixes 同时用于函数、类型和宏的归组；
# 匹配不到的项归到第一组。
PAGES = [
    {
        "key": "confc",
        "file": "confc.h",
        "groups": [
            ("util", "通用工具", ("confc_",)),
            ("ini", "INI", ("ini_",)),
            ("toml", "TOML", ("toml_", "TOML_")),
            ("yaml", "YAML", ("yaml_", "YAML_")),
            ("json", "JSON", ("json_", "JSON_")),
        ],
    },
    {
        "key": "darray",
        "file": "darray.h",
        "groups": [("api", "", ("da_",))],
    },
    {
        "key": "input",
        "file": "input.h",
        "groups": [("api", "", ("input",))],
    },
    {
        "key": "rbtree",
        "file": "rbtree.h",
        "groups": [("api", "", ("rbtree_",))],
    },
    {
        "key": "markuplang",
        "file": "markuplang.h",
        "groups": [("api", "", ("html_", "HTML_"))],
    },
]

DOCTYPE = ('<!DOCTYPE HTML PUBLIC "-//W3C//DTD HTML 4.01 Transitional//EN" '
           '"http://www.w3.org/TR/html4/loose.dtd">')

BLOCK_TAGS = {
    "para", "parameterlist", "simplesect", "itemizedlist", "orderedlist",
    "programlisting", "verbatim", "table", "heading",
}

# 中文注释在源码里按行折行，Doxygen 会把换行变成空格。两个汉字/全角标点
# 之间的空格是折行产生的，渲染时去掉；中英文之间的空格保留。
CJK_RANGES = "\u2e80-\u9fff\u3000-\u303f\uff00-\uffef"


def normalize_text(text):
    text = re.sub(r"\s+", " ", text or "")
    return re.sub(
        r"(?<=[%s])\s+(?=[%s])" % (CJK_RANGES, CJK_RANGES),
        "",
        text,
    )

KIND_LABELS = {
    "struct": "结构体",
    "enum": "枚举",
    "typedef": "类型别名",
    "function": "函数",
    "define": "宏",
}


def e(text):
    """转义为 HTML 文本。"""
    return html.escape(text or "", quote=False)


def one_line(text):
    return re.sub(r"\s+", " ", text or "").strip()


def element_text(el):
    if el is None:
        return ""
    return one_line("".join(el.itertext()))


def has_text(el):
    return el is not None and element_text(el) != ""


# ---------------------------------------------------------------------------
# Doxygen 描述（XML 片段）渲染
# ---------------------------------------------------------------------------

def render_mixed(el):
    parts = []

    if el.text:
        parts.append(e(normalize_text(el.text)))

    for child in el:
        if child.tag in BLOCK_TAGS:
            parts.append(render_block(child))
        else:
            parts.append(render_inline(child))
        if child.tail:
            parts.append(e(normalize_text(child.tail)))

    return "".join(parts)


def render_inline(el):
    tag = el.tag
    if tag == "bold":
        return "<strong>%s</strong>" % render_mixed(el)
    if tag == "emphasis":
        return "<em>%s</em>" % render_mixed(el)
    if tag == "computeroutput":
        return "<code>%s</code>" % render_mixed(el)
    if tag == "ref":
        return "<code>%s</code>" % e(element_text(el))
    if tag == "ulink":
        return '<a href="%s">%s</a>' % (e(el.get("url", "")), render_mixed(el))
    if tag == "linebreak":
        return "<br>"
    if tag == "sp":
        return " "
    if tag == "anchor":
        return ""
    return render_mixed(el)


def strip_para(text):
    text = text.strip()
    m = re.fullmatch(r"<p>(.*)</p>", text, flags=re.S)
    if m:
        return m.group(1).strip()
    return text


def render_parameterlist(el):
    kind = el.get("kind", "param")
    title = {
        "param": "参数",
        "templateparam": "模板参数",
        "retval": "返回值",
    }.get(kind, "参数")

    rows = []
    for item in el.findall("parameteritem"):
        names = []
        for pname in item.iter("parametername"):
            direction = pname.get("direction", "")
            label = "<code>%s</code>" % e(element_text(pname))
            if direction:
                label += ' <span class="dir">%s</span>' % e(direction)
            names.append(label)

        desc_el = item.find("parameterdescription")
        desc = strip_para(render_mixed(desc_el)) if desc_el is not None else ""
        rows.append(
            '<tr><td class="pname">%s</td><td>%s</td></tr>'
            % ("<br>".join(names), desc)
        )

    return (
        '<table class="params"><tr><th>%s</th><th>说明</th></tr>%s</table>'
        % (e(title), "".join(rows))
    )


def render_simplesect(el):
    kind = el.get("kind", "note")
    labels = {
        "return": "返回",
        "note": "注意",
        "warning": "警告",
        "see": "参见",
        "since": "自",
        "pre": "前置条件",
        "post": "后置条件",
    }
    cls = "ret" if kind == "return" else "note"
    inner = strip_para(render_mixed(el)).strip()
    return '<div class="%s"><span class="label">%s</span>%s</div>' % (
        cls, e(labels.get(kind, kind)), inner)


def render_block(el):
    tag = el.tag

    if tag == "para":
        inner = render_mixed(el).strip()
        for child in el:
            if child.tag in BLOCK_TAGS:
                return '<div class="para">%s</div>' % inner
        return "<p>%s</p>" % inner

    if tag == "parameterlist":
        return render_parameterlist(el)

    if tag == "simplesect":
        return render_simplesect(el)

    if tag in ("itemizedlist", "orderedlist"):
        list_tag = "ul" if tag == "itemizedlist" else "ol"
        items = "".join(
            "<li>%s</li>" % strip_para(render_mixed(li))
            for li in el.findall("listitem")
        )
        return "<%s>%s</%s>" % (list_tag, items, list_tag)

    if tag in ("programlisting", "verbatim"):
        return '<pre class="code">%s</pre>' % e(
            "".join(el.itertext()).strip("\n"))

    if tag in ("briefdescription", "detaileddescription", "parameterdescription"):
        return render_mixed(el)

    return render_inline(el)


def render_description(el):
    if el is None:
        return ""
    return render_mixed(el).strip()


# ---------------------------------------------------------------------------
# 源码辅助：字段注释、内嵌匿名结构体
# ---------------------------------------------------------------------------

def clean_comment(block):
    block = block.strip()
    block = re.sub(r"^/\*+", "", block)
    block = re.sub(r"\*/$", "", block)
    lines = []
    for line in block.splitlines():
        line = line.strip()
        line = re.sub(r"^\*+\s?", "", line)
        if line:
            lines.append(line)
    return one_line(" ".join(lines))


def preceding_comment(lines, lineno):
    """取声明前紧挨着的普通 /* ... */ 注释；Doxygen 注释交给 XML。"""
    index = lineno - 2
    blank = 0
    while index >= 0 and not lines[index].strip():
        index -= 1
        blank += 1
        if blank > 2:
            return ""
    if index < 0:
        return ""
    if not lines[index].rstrip().endswith("*/"):
        return ""

    start = index
    while start >= 0 and "/*" not in lines[start]:
        start -= 1
    if start < 0:
        return ""

    # 说明必须是独立的一行注释；`int x; /* ... */` 属于字段自己的行尾注释，
    # 不能当成后面字段的说明。
    if lines[start][:lines[start].index("/*")].strip():
        return ""

    block = "\n".join(lines[start:index + 1])
    if block.lstrip().startswith("/**"):
        return ""
    return clean_comment(block)


def field_comment(lines, lineno):
    raw = lines[lineno - 1] if 0 <= lineno - 1 < len(lines) else ""
    match = re.search(r"/\*\s*(.*?)\s*\*/", raw)
    if match:
        return clean_comment(match.group(1))
    return preceding_comment(lines, lineno)


def nested_struct_type(line):
    """把 struct{char *arr;size_t size,real;} 变成可读的 struct { ... }。"""
    match = re.search(r"struct\s*\{", line)
    if not match:
        return ""
    start = line.index("{", match.start())
    depth = 0
    for i in range(start, len(line)):
        ch = line[i]
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth == 0:
                body = line[start + 1:i]
                body = re.sub(r"\s+", " ", body).strip()
                body = re.sub(r";\s*", "; ", body)
                body = re.sub(r",\s*", ", ", body)
                body = body.rstrip("; ").strip()
                return "struct { %s }" % body
    return ""


# ---------------------------------------------------------------------------
# C 声明格式化
# ---------------------------------------------------------------------------

def param_text(param):
    typ = element_text(param.find("type"))
    name = element_text(param.find("declname"))
    if name:
        if typ.endswith("*"):
            text = typ + name
        elif typ:
            text = typ + " " + name
        else:
            text = name
    else:
        text = typ

    default = param.find("defval")
    if default is not None:
        text += " = " + element_text(default)
    return text


def function_signature(member):
    ret = element_text(member.find("type"))
    name = element_text(member.find("name"))
    params = [param_text(p) for p in member.findall("param")]

    if ret:
        head = ret + ("" if ret.endswith("*") else " ") + name
    else:
        head = name

    one = "%s(%s);" % (head, ", ".join(params))
    if len(one) <= 92:
        return one

    lines = [head + "("]
    for index, param in enumerate(params):
        suffix = "," if index + 1 < len(params) else ""
        lines.append("    " + param + suffix)
    lines.append(");")
    return "\n".join(lines)


def typedef_declaration(member):
    name = element_text(member.find("name"))
    typ = element_text(member.find("type"))
    args = element_text(member.find("argsstring"))

    # Doxygen 对函数指针 typedef 的 definition 是 `typedef void(*) name(...)`，
    # 不是合法 C；用 type/argsstring 重新拼。
    if "(*)" in typ:
        base = typ.replace("(*)", "").strip()
        return "typedef %s (*%s)%s;" % (base, name, args)

    definition = element_text(member.find("definition"))
    if not definition:
        definition = "typedef %s %s" % (typ, name)
    definition = re.sub(r"\(\*\s*", "(*", definition)
    return definition + ";"


def macro_declaration(member):
    name = element_text(member.find("name"))
    params = [
        element_text(p.find("defname"))
        for p in member.findall("param")
    ]
    head = "#define " + name
    if params:
        head += "(" + ", ".join(params) + ")"

    init_el = member.find("initializer")
    raw = "".join(init_el.itertext()) if init_el is not None else ""
    raw = raw.replace("\r\n", "\n")

    if "\\\n" in raw or raw.rstrip().endswith("\\"):
        body = []
        for line in raw.split("\n"):
            line = line.rstrip()
            if line.endswith("\\"):
                line = line[:-1].rstrip()
            body.append(line)
        while body and not body[-1].strip():
            body.pop()
        rendered = []
        for index, line in enumerate(body):
            suffix = " \\" if index + 1 < len(body) else ""
            rendered.append("    " + line + suffix)
        return head + " \\\n" + "\n".join(rendered)

    init = one_line(raw)
    return head + (" " + init if init else "")


# ---------------------------------------------------------------------------
# 数据收集
# ---------------------------------------------------------------------------

def load_compound(xml_dir, refid):
    root = ET.parse(xml_dir / (refid + ".xml")).getroot()
    return root.find("compounddef")


def collect_struct_fields(compound, source_lines):
    fields = []
    for section in compound.findall("sectiondef"):
        if section.get("kind") != "public-attrib":
            continue
        for member in section.findall("memberdef"):
            if member.get("kind") != "variable":
                continue

            name = element_text(member.find("name"))
            typ = element_text(member.find("type"))
            location = member.find("location")
            line = int(location.get("line")) if location is not None else 0

            if "::@" in typ:
                source = source_lines[line - 1] if 0 <= line - 1 < len(source_lines) else ""
                typ = nested_struct_type(source) or "struct"

            fields.append({
                "name": name,
                "type": typ,
                "bitfield": member.findtext("bitfield"),
                "desc": field_comment(source_lines, line) if line else "",
                "line": line,
            })

    fields.sort(key=lambda field: field["line"])
    return fields


def assign_group(name, groups):
    for gid, _title, prefixes in groups:
        for prefix in prefixes:
            if name == prefix or name.startswith(prefix):
                return gid
    return groups[0][0]


def collect_page(xml_dir, file_refid, page, notes, header_path):
    source_lines = header_path.read_text(encoding="utf-8").splitlines()
    file_cd = load_compound(xml_dir, file_refid)

    struct_names = set()
    structs = []
    for refid in [el.get("refid") for el in file_cd.findall("innerclass")]:
        compound = load_compound(xml_dir, refid)
        name = element_text(compound.find("compoundname"))
        if not name or "::" in name:
            continue
        struct_names.add(name)
        location = compound.find("location")
        line = int(location.get("line")) if location is not None else 0
        structs.append({
            "kind": "struct",
            "name": name,
            "line": line,
            "compound": compound,
            "fields": collect_struct_fields(compound, source_lines),
        })

    enums = []
    typedefs = []
    defines = []
    functions = []

    for section in file_cd.findall("sectiondef"):
        kind = section.get("kind")
        for member in section.findall("memberdef"):
            member_kind = member.get("kind")
            name = element_text(member.find("name"))
            location = member.find("location")
            line = int(location.get("line")) if location is not None else 0

            if member_kind == "enum":
                values = []
                for value in member.findall("enumvalue"):
                    values.append({
                        "name": element_text(value.find("name")),
                        "init": element_text(value.find("initializer")),
                    })
                enums.append({
                    "kind": "enum",
                    "name": name,
                    "line": line,
                    "values": values,
                })

            elif member_kind == "typedef":
                if name in ("size_t", "ssize_t") or name in struct_names:
                    continue
                typedefs.append({
                    "kind": "typedef",
                    "name": name,
                    "line": line,
                    "decl": typedef_declaration(member),
                })

            elif member_kind == "define":
                defines.append({
                    "kind": "define",
                    "name": name,
                    "line": line,
                    "decl": macro_declaration(member),
                })

            elif member_kind == "function":
                functions.append({
                    "kind": "function",
                    "name": name,
                    "line": line,
                    "member": member,
                    "signature": function_signature(member),
                })

    types = structs + enums + typedefs
    types.sort(key=lambda item: item["line"])
    functions.sort(key=lambda item: item["line"])
    defines.sort(key=lambda item: item["line"])

    groups = page["groups"]
    grouped_types = {gid: [] for gid, _title, _prefixes in groups}
    grouped_functions = {gid: [] for gid, _title, _prefixes in groups}
    grouped_defines = {gid: [] for gid, _title, _prefixes in groups}

    for item in types:
        grouped_types[assign_group(item["name"], groups)].append(item)
    for item in functions:
        grouped_functions[assign_group(item["name"], groups)].append(item)
    for item in defines:
        grouped_defines[assign_group(item["name"], groups)].append(item)

    return {
        "types": types,
        "functions": functions,
        "defines": defines,
        "grouped_types": grouped_types,
        "grouped_functions": grouped_functions,
        "grouped_defines": grouped_defines,
    }


# ---------------------------------------------------------------------------
# 页面渲染
# ---------------------------------------------------------------------------

STYLE_CSS = """\
body {
    margin: 0;
    padding: 0;
    background: #f2f5f8;
    color: #1f2933;
    font-family: "Segoe UI", "Microsoft YaHei", "PingFang SC", Arial, sans-serif;
    font-size: 15px;
    line-height: 1.7;
}
a { color: #0b63a8; text-decoration: none; }
a:hover { text-decoration: underline; }

.topbar {
    background: #1f2933;
    color: #cbd2d9;
    padding: 10px 0;
}
.topbar-inner {
    max-width: 1040px;
    margin: 0 auto;
    padding: 0 24px;
}
.brand {
    color: #ffffff;
    font-size: 18px;
    font-weight: 600;
    margin-right: 18px;
}
.toplinks a {
    color: #cbd2d9;
    margin-right: 14px;
}
.toplinks a.current { color: #ffffff; font-weight: 600; }

.wrap {
    max-width: 1040px;
    margin: 0 auto;
    padding: 24px;
}

.pagehead, .card, .fn, .toc, .intro {
    background: #ffffff;
    border: 1px solid #d9e2ec;
}
.pagehead {
    padding: 22px 28px;
    margin-bottom: 18px;
}
h1 {
    margin: 0 0 2px 0;
    font-size: 28px;
    color: #102a43;
    font-family: Consolas, "Courier New", monospace;
}
.subtitle {
    margin: 0 0 12px 0;
    color: #52606d;
    font-size: 16px;
}
.lead { margin: 0 0 10px 0; }
.tips {
    margin: 10px 0 0 0;
    padding-left: 20px;
    color: #3e4c59;
}
.tips li { margin: 3px 0; }

.toc {
    padding: 10px 18px;
    margin-bottom: 18px;
    color: #52606d;
}
.toc strong { color: #102a43; margin-right: 10px; }
.toc a { margin-right: 16px; }
.count {
    display: inline-block;
    margin-left: 6px;
    padding: 0 7px;
    background: #e4eaf1;
    color: #486581;
    font-size: 12px;
    font-weight: normal;
    line-height: 20px;
}
h2 {
    margin: 30px 0 12px 0;
    padding-bottom: 6px;
    border-bottom: 2px solid #0b63a8;
    color: #102a43;
    font-size: 22px;
}
h3 {
    margin: 22px 0 10px 0;
    color: #243b53;
    font-size: 17px;
}

.card, .fn { margin-bottom: 14px; }
.card-head, .fn-head {
    padding: 10px 14px;
    background: #eef2f7;
    border-bottom: 1px solid #d9e2ec;
}
.name {
    color: #0b4f8a;
    font-family: Consolas, "Courier New", monospace;
    font-size: 15px;
    font-weight: 600;
}
.kind {
    margin-left: 10px;
    color: #627d98;
    font-size: 12px;
}
.brief { padding: 10px 14px 0 14px; }
.brief p:first-child { margin-top: 0; }
.brief p:last-child { margin-bottom: 0; }
.detail { padding: 0 14px 10px 14px; }
.detail p { margin: 8px 0; }

pre.sig, pre.decl {
    margin: 10px 14px;
    padding: 10px 14px;
    background: #f5f7fa;
    border-left: 4px solid #0b63a8;
    color: #243b53;
    font-family: Consolas, "Courier New", monospace;
    font-size: 13px;
    line-height: 1.55;
    white-space: pre-wrap;
    word-wrap: break-word;
    overflow: auto;
}
pre.code {
    padding: 10px 14px;
    background: #f5f7fa;
    border: 1px solid #d9e2ec;
    font-family: Consolas, "Courier New", monospace;
    font-size: 13px;
    overflow: auto;
}

table { border-collapse: collapse; width: 100%; }
.fields { margin: 10px 0 0 0; }
.fields th, .fields td {
    border-top: 1px solid #e4e9f0;
    padding: 6px 14px;
    text-align: left;
    vertical-align: top;
}
.fields th {
    background: #f8fafc;
    color: #52606d;
    font-weight: 600;
    font-size: 13px;
}
.fields .fname { white-space: nowrap; width: 1%; }
.fields .ftype { color: #334e68; }
.bitfield { color: #829ab1; }

.params { margin: 8px 0; }
.params th, .params td {
    border-top: 1px solid #edf1f5;
    padding: 5px 8px;
    text-align: left;
    vertical-align: top;
}
.params th { color: #52606d; font-size: 13px; }
.params .pname { white-space: nowrap; width: 1%; }
.params .pname code { background: none; }
.dir { color: #829ab1; font-size: 12px; margin-left: 3px; }

.ret, .note {
    margin: 10px 0;
    padding: 7px 12px;
    border-left: 3px solid #2f80c8;
    background: #f0f7ff;
}
.note {
    border-left-color: #d9a300;
    background: #fff8e6;
}
.ret .label, .note .label {
    margin-right: 7px;
    font-weight: 600;
    color: #1d5f99;
}
.note .label { color: #8a6400; }

.anchor { color: #b0bec5; margin-right: 6px; }
.anchor:hover { color: #0b63a8; text-decoration: none; }

code {
    padding: 0 3px;
    background: #f1f4f8;
    color: #243b53;
    font-family: Consolas, "Courier New", monospace;
    font-size: 13px;
}
pre code { background: none; padding: 0; }
pre.sig code, pre.decl code { background: none; }

.footer {
    margin: 30px 0 10px 0;
    color: #7b8794;
    font-size: 13px;
    text-align: center;
}

.intro {
    margin-bottom: 18px;
    padding: 4px 18px;
}
.intro h2 { border-bottom: none; margin-top: 18px; }
.page-list { margin: 0 0 18px 0; }
.page-list th, .page-list td {
    border-top: 1px solid #e4e9f0;
    padding: 8px 12px;
    text-align: left;
    vertical-align: top;
}
.page-list th {
    background: #eef2f7;
    color: #52606d;
    font-size: 13px;
}
.page-list td.name-cell {
    white-space: nowrap;
    font-family: Consolas, "Courier New", monospace;
    font-size: 14px;
}
.muted { color: #829ab1; }
"""


def note_brief(notes, kind, name):
    return notes.get(kind, {}).get(name, {}).get("brief", "")


def topbar(current_key, pages):
    links = []
    for page in pages:
        cls = ' class="current"' if page["key"] == current_key else ""
        links.append(
            '<a href="%s.html"%s>%s</a>'
            % (page["key"], cls, e(page["file"]))
        )
    return (
        '<div class="topbar"><div class="topbar-inner">'
        '<a class="brand" href="index.html">CDS</a>'
        '<span class="toplinks">%s</span>'
        "</div></div>" % "".join(links)
    )


def render_type_card(item, notes):
    name = item["name"]
    kind = item["kind"]
    brief = note_brief(notes, "types", name)

    parts = ['<div class="card" id="type-%s">' % e(name)]
    parts.append(
        '<div class="card-head"><code class="name">%s</code>'
        '<span class="kind">%s</span></div>'
        % (e(name), e(KIND_LABELS.get(kind, kind)))
    )
    if brief:
        parts.append('<div class="brief"><p>%s</p></div>' % brief)

    if kind == "struct":
        fields = item["fields"]
        if fields:
            has_desc = any(field["desc"] for field in fields)
            head = '<tr><th>字段</th><th>类型</th>'
            if has_desc:
                head += "<th>说明</th>"
            head += "</tr>"
            parts.append('<table class="fields">%s' % head)
            for field in fields:
                field_name = e(field["name"])
                if field["bitfield"]:
                    field_name += (
                        ' <span class="bitfield">: %s</span>'
                        % e(field["bitfield"])
                    )
                row = (
                    '<tr><td class="fname"><code>%s</code></td>'
                    '<td class="ftype"><code>%s</code></td>'
                    % (field_name, e(field["type"]))
                )
                if has_desc:
                    desc = e(field["desc"]) if field["desc"] else '<span class="muted">—</span>'
                    row += "<td>%s</td>" % desc
                row += "</tr>"
                parts.append(row)
            parts.append("</table>")

    elif kind == "enum":
        values = item["values"]
        if values:
            has_init = any(value["init"] for value in values)
            head = "<tr><th>枚举值</th>"
            if has_init:
                head += "<th>值</th>"
            head += "</tr>"
            parts.append('<table class="fields">%s' % head)
            for value in values:
                row = '<tr><td class="fname"><code>%s</code></td>' % e(value["name"])
                if has_init:
                    row += '<td class="ftype"><code>%s</code></td>' % e(value["init"])
                row += "</tr>"
                parts.append(row)
            parts.append("</table>")

    elif kind == "typedef":
        parts.append('<pre class="decl">%s</pre>' % e(item["decl"]))

    parts.append("</div>")
    return "".join(parts)


def render_function_card(item, notes, source_lines):
    member = item["member"]
    name = item["name"]

    brief_el = member.find("briefdescription")
    detail_el = member.find("detaileddescription")

    brief_html = ""
    if has_text(brief_el):
        brief_html = render_description(brief_el)
    else:
        note = note_brief(notes, "functions", name)
        if note:
            brief_html = "<p>%s</p>" % note
        else:
            comment = preceding_comment(
                source_lines,
                int(member.find("location").get("line")),
            )
            if comment:
                brief_html = "<p>%s</p>" % e(comment)

    detail_html = render_description(detail_el) if has_text(detail_el) else ""

    parts = ['<div class="fn" id="fn-%s">' % e(name)]
    parts.append(
        '<div class="fn-head"><a class="anchor" href="#fn-%s">#</a>'
        '<code class="name">%s</code></div>'
        % (e(name), e(name))
    )
    parts.append('<pre class="sig">%s</pre>' % e(item["signature"]))
    if brief_html:
        parts.append('<div class="brief">%s</div>' % brief_html)
    if detail_html:
        parts.append('<div class="detail">%s</div>' % detail_html)
    parts.append("</div>")
    return "".join(parts)


def render_macro_card(item, notes):
    name = item["name"]
    brief = note_brief(notes, "macros", name)

    parts = ['<div class="card" id="macro-%s">' % e(name)]
    parts.append(
        '<div class="card-head"><code class="name">%s</code>'
        '<span class="kind">宏</span></div>' % e(name)
    )
    parts.append('<pre class="decl">%s</pre>' % e(item["decl"]))
    if brief:
        parts.append('<div class="brief"><p>%s</p></div>' % brief)
    parts.append("</div>")
    return "".join(parts)


def render_page(page, notes, pages, data, header_path):
    source_lines = header_path.read_text(encoding="utf-8").splitlines()
    meta = notes.get("headers", {}).get(page["key"], {})
    title = meta.get("title", page["file"])
    window_title = meta.get("chm_label", page["file"])
    subtitle = meta.get("subtitle", "")
    lead = meta.get("lead", "")
    tips = meta.get("tips", [])

    groups = page["groups"]

    out = [DOCTYPE, '<html lang="zh-CN"><head>',
           '<meta http-equiv="Content-Type" content="text/html; charset=utf-8">',
           "<title>%s</title>" % e(window_title),
           '<link rel="stylesheet" href="style.css">',
           "</head><body>",
           topbar(page["key"], pages),
           '<div class="wrap">']

    out.append('<div class="pagehead">')
    out.append("<h1>%s</h1>" % e(title))
    if subtitle:
        out.append('<p class="subtitle">%s</p>' % subtitle)
    if lead:
        out.append('<p class="lead">%s</p>' % lead)
    if tips:
        out.append('<ul class="tips">')
        for tip in tips:
            out.append("<li>%s</li>" % tip)
        out.append("</ul>")
    out.append("</div>")

    # 本页导航
    nav = ['<div class="toc"><strong>本页</strong>']
    if data["types"]:
        nav.append(
            '<a href="#types">类型 <span class="count">%d</span></a>'
            % len(data["types"])
        )
    if data["functions"]:
        nav.append(
            '<a href="#functions">函数 <span class="count">%d</span></a>'
            % len(data["functions"])
        )
    if data["defines"]:
        nav.append(
            '<a href="#macros">宏 <span class="count">%d</span></a>'
            % len(data["defines"])
        )
    nav.append("</div>")
    out.extend(nav)

    if data["types"]:
        out.append('<h2 id="types">类型 <span class="count">%d</span></h2>'
                   % len(data["types"]))
        for gid, group_title, _prefixes in groups:
            items = data["grouped_types"][gid]
            if not items:
                continue
            if group_title:
                out.append('<h3 id="types-%s">%s <span class="count">%d</span></h3>'
                           % (gid, e(group_title), len(items)))
            for item in items:
                out.append(render_type_card(item, notes))

    if data["functions"]:
        out.append('<h2 id="functions">函数 <span class="count">%d</span></h2>'
                   % len(data["functions"]))
        for gid, group_title, _prefixes in groups:
            items = data["grouped_functions"][gid]
            if not items:
                continue
            if group_title:
                out.append('<h3 id="functions-%s">%s <span class="count">%d</span></h3>'
                           % (gid, e(group_title), len(items)))
            for item in items:
                out.append(render_function_card(item, notes, source_lines))

    if data["defines"]:
        out.append('<h2 id="macros">宏 <span class="count">%d</span></h2>'
                   % len(data["defines"]))
        for gid, group_title, _prefixes in groups:
            items = data["grouped_defines"][gid]
            if not items:
                continue
            if group_title:
                out.append('<h3 id="macros-%s">%s <span class="count">%d</span></h3>'
                           % (gid, e(group_title), len(items)))
            for item in items:
                out.append(render_macro_card(item, notes))

    out.append('<div class="footer">由 tools/docgen/gen_docs.py 从 %s 生成</div>'
               % e(page["file"]))
    out.append("</div></body></html>")
    return "\n".join(out)


QUICKSTART = """\
/* 只在一个 .c 文件里定义实现 */
#define DARRAY_IMPLEMENTATION
#include "darray.h"

#define RBTREE_IMPLEMENTATION
#include "rbtree.h"

#define CONFC_IMPLEMENTATION
#include "confc.h"

#define MARKUPLANG_IMPLEMENTATION
#include "markuplang.h"

#define INPUT_IMPLEMENTATION
#include "input.h"
"""


def render_index(notes, pages, page_data):
    meta = notes.get("index", {})
    title = meta.get("title", "CDS 参考手册")
    window_title = meta.get("chm_title", "CDS Reference")
    lead = meta.get("lead", "")
    tips = meta.get("tips", [])

    out = [DOCTYPE, '<html lang="zh-CN"><head>',
           '<meta http-equiv="Content-Type" content="text/html; charset=utf-8">',
           "<title>%s</title>" % e(window_title),
           '<link rel="stylesheet" href="style.css">',
           "</head><body>",
           topbar("index", pages),
           '<div class="wrap">']

    out.append('<div class="pagehead">')
    out.append("<h1>%s</h1>" % e(title))
    if lead:
        out.append('<p class="lead">%s</p>' % lead)
    if tips:
        out.append('<ul class="tips">')
        for tip in tips:
            out.append("<li>%s</li>" % tip)
        out.append("</ul>")
    out.append("</div>")

    out.append('<div class="intro"><h2>模块</h2>')
    out.append('<table class="page-list"><tr><th>头文件</th><th>内容</th>'
               "<th>规模</th></tr>")
    for page in pages:
        data = page_data[page["key"]]
        meta_page = notes.get("headers", {}).get(page["key"], {})
        subtitle = meta_page.get("subtitle", "")
        size = []
        if data["types"]:
            size.append("%d 个类型" % len(data["types"]))
        if data["functions"]:
            size.append("%d 个函数" % len(data["functions"]))
        if data["defines"]:
            size.append("%d 个宏" % len(data["defines"]))
        out.append(
            '<tr><td class="name-cell"><a href="%s.html">%s</a></td>'
            "<td>%s</td><td>%s</td></tr>"
            % (page["key"], e(page["file"]), subtitle, " · ".join(size))
        )
    out.append("</table></div>")

    out.append('<div class="intro"><h2>快速开始</h2>')
    out.append('<pre class="code">%s</pre>' % e(QUICKSTART))
    out.append("<p>其它源文件只需要 <code>#include</code> 对应的头文件；"
               "实现宏只能在一个 .c 文件里定义。</p>")
    out.append("</div>")

    out.append('<div class="footer">由 tools/docgen/gen_docs.py 生成</div>')
    out.append("</div></body></html>")
    return "\n".join(out)


# ---------------------------------------------------------------------------
# CHM 工程文件
# ---------------------------------------------------------------------------

def write_hhp(out_dir, pages, notes):
    meta = notes.get("index", {})
    title = meta.get("chm_title", "CDS Reference")
    files = ["html/index.html", "html/style.css"]
    files.extend("html/%s.html" % page["key"] for page in pages)

    lines = [
        "[OPTIONS]",
        "Title=%s" % title,
        "Default topic=html/index.html",
        "Compiled file=CDS.chm",
        "Contents file=toc.hhc",
        "Index file=cds.hhk",
        # HTML Help 的导航栏（hhc/hhk）按 ANSI 代码页解释，不能放 UTF-8
        # 中文；这里只保留 LCID，标签用 ASCII。
        "Language=0x804",
        "Display compile progress=No",
        "Full-text search=Yes",
        "",
        "[FILES]",
    ]
    lines.extend(files)
    (out_dir / "cds.hhp").write_text("\n".join(lines) + "\n", encoding="utf-8")


def write_hhc(out_dir, pages, notes):
    items = [
        '<LI><OBJECT type="text/sitemap">'
        '<param name="Name" value="Overview">'
        '<param name="Local" value="html/index.html">'
        "</OBJECT>"
    ]
    for page in pages:
        meta = notes.get("headers", {}).get(page["key"], {})
        label = meta.get("chm_label", page["file"])
        items.append(
            '<LI><OBJECT type="text/sitemap">'
            '<param name="Name" value="%s">'
            '<param name="Local" value="html/%s.html">'
            "</OBJECT>" % (e(label), page["key"])
        )

    document = "\n".join([
        "<!DOCTYPE HTML PUBLIC \"-//IETF//DTD HTML//EN\">",
        "<HTML><HEAD>",
        '<meta name="GENERATOR" content="CDS docgen">',
        "</HEAD><BODY>",
        '<OBJECT type="text/site properties">',
        '<param name="ImageType" value="Folder">',
        "</OBJECT>",
        "<UL>",
        *items,
        "</UL>",
        "</BODY></HTML>",
        "",
    ])
    (out_dir / "toc.hhc").write_text(document, encoding="utf-8")


def write_hhk(out_dir, pages, page_data):
    entries = []
    for page in pages:
        data = page_data[page["key"]]
        for item in data["types"]:
            entries.append((item["name"], "%s.html#type-%s"
                            % (page["key"], item["name"])))
            if item["kind"] == "enum":
                for value in item["values"]:
                    entries.append((value["name"], "%s.html#type-%s"
                                    % (page["key"], item["name"])))
        for item in data["functions"]:
            entries.append((item["name"], "%s.html#fn-%s"
                            % (page["key"], item["name"])))
        for item in data["defines"]:
            entries.append((item["name"], "%s.html#macro-%s"
                            % (page["key"], item["name"])))

    entries.sort(key=lambda entry: entry[0].lower())

    items = []
    for name, local in entries:
        items.append(
            '<LI><OBJECT type="text/sitemap">'
            '<param name="Name" value="%s">'
            '<param name="Local" value="html/%s">'
            "</OBJECT>" % (e(name), local)
        )

    document = "\n".join([
        "<!DOCTYPE HTML PUBLIC \"-//IETF//DTD HTML//EN\">",
        "<HTML><HEAD>",
        '<meta name="GENERATOR" content="CDS docgen">',
        "</HEAD><BODY>",
        "<UL>",
        *items,
        "</UL>",
        "</BODY></HTML>",
        "",
    ])
    (out_dir / "cds.hhk").write_text(document, encoding="utf-8")


# ---------------------------------------------------------------------------
# main
# ---------------------------------------------------------------------------

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--xml", required=True, help="Doxygen XML 输出目录")
    parser.add_argument("--out", default="docs", help="文档输出目录")
    parser.add_argument("--notes", required=True, help="补充说明 TOML")
    parser.add_argument("headers", nargs="+", help="参与生成的头文件")
    args = parser.parse_args()

    xml_dir = Path(args.xml)
    out_dir = Path(args.out)
    html_dir = out_dir / "html"

    if not (xml_dir / "index.xml").exists():
        print("错误：%s 里没有 index.xml，先运行 doxygen" % xml_dir,
              file=sys.stderr)
        return 1

    notes = tomllib.loads(Path(args.notes).read_text(encoding="utf-8"))
    header_paths = {Path(path).name: Path(path) for path in args.headers}

    index = ET.parse(xml_dir / "index.xml").getroot()
    file_refs = {
        compound.findtext("name"): compound.get("refid")
        for compound in index.findall("compound")
        if compound.get("kind") == "file"
    }

    html_dir.mkdir(parents=True, exist_ok=True)
    for old in html_dir.glob("*"):
        if old.is_file():
            old.unlink()
    for name in ("cds.hhp", "toc.hhc", "cds.hhk"):
        old = out_dir / name
        if old.exists():
            old.unlink()

    page_data = {}
    for page in PAGES:
        if page["file"] not in file_refs:
            print("错误：Doxygen XML 里没有 %s" % page["file"], file=sys.stderr)
            return 1
        if page["file"] not in header_paths:
            print("错误：没有传入 %s" % page["file"], file=sys.stderr)
            return 1
        page_data[page["key"]] = collect_page(
            xml_dir,
            file_refs[page["file"]],
            page,
            notes,
            header_paths[page["file"]],
        )

    (html_dir / "style.css").write_text(STYLE_CSS, encoding="utf-8")
    (html_dir / "index.html").write_text(
        render_index(notes, PAGES, page_data), encoding="utf-8")

    for page in PAGES:
        document = render_page(
            page,
            notes,
            PAGES,
            page_data[page["key"]],
            header_paths[page["file"]],
        )
        (html_dir / (page["key"] + ".html")).write_text(
            document, encoding="utf-8")

    write_hhp(out_dir, PAGES, notes)
    write_hhc(out_dir, PAGES, notes)
    write_hhk(out_dir, PAGES, page_data)

    for page in PAGES:
        data = page_data[page["key"]]
        print("%-10s %2d 类型  %2d 函数  %2d 宏 -> %s"
              % (page["file"], len(data["types"]), len(data["functions"]),
                 len(data["defines"]), html_dir / (page["key"] + ".html")))
    return 0


if __name__ == "__main__":
    sys.exit(main())
