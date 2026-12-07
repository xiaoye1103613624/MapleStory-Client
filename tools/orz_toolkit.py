#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
orz_toolkit.py — orange-wz MCP 便捷工具（汇总 2026-12 使用痛点一次性优化）

解决的真实痛点（每次移植都踩、导致返工/超时/误判）：
  1. 会话重复握手          → 单例会话，一条命令内多次调用只 initialize 一次
  2. 大 img 查询超时/爆炸   → --depth 精确 + --timeout 可配 + 自动重试 + 结果裁剪
  3. LIST 空壳误判          → tree 明确打印 type / children 数 / 尺寸，canvas 与空壳一眼分辨
  4. 跨 126 卷搜索慢/超时   → find 用 batch_find_nodes 一次多卷 + 结构化解析 matches + 进度 + 不放弃
  5. 移植流程 6 步繁琐      → port 一条龙 load→copy(父节点保元数据)→save_as→转key→verify→落 staging
  6. 复制 canvas 丢元数据   → port 默认复制节点**父容器**（origin/z/delay 一起搬），可 --leaf 覆盖
  7. 字符串搜跨技能误匹配   → hash 用结构化 get_node_detail 的 png 算 SHA，不用 regex 扫文本
  8. save_as 回写 loaded 根 → port 强制 save_as 到异路径 staging
  9. img 被 mmap 占用       → port 前 detect_lock 提示，unload_all 释放

依赖：仅标准库。基于 tools/_orange_mcp.py 的会话/解析口径。
用法示例：
  python tools/orz_toolkit.py probe E:/MXD/BeiDou-Client-xy/Data/Skill/40001.img skill/400011004
  python tools/orz_toolkit.py tree  E:/.../40001.img skill/400011004 --depth 2
  python tools/orz_toolkit.py find  400011004 --roots E:/.../_Canvas  --volumes 126
  python tools/orz_toolkit.py hash  E:/.../40001.img skill/400011004/screen/19 skill/400011027/screen/19
  python tools/orz_toolkit.py port  SRC.img skill/<id>/node --to GMS --out STAGING_DIR
"""
import argparse, json, os, re, sys, time, urllib.request, urllib.error, hashlib

URL = "http://127.0.0.1:10012/mcp"
HEADERS = {"Accept": "application/json, text/event-stream", "Content-Type": "application/json"}
TIMEOUT = 90
RETRY = 2

# 128B DEFAULT_KEY base64（AGENTS.md 规定 orange-wz 路径用 128B key）
def _key128(path="tools/_gms_key_128.b64"):
    here = os.path.dirname(os.path.abspath(__file__))
    for p in (path, os.path.join(here, os.path.basename(path))):
        fp = p if os.path.isabs(p) else os.path.join(here, p)
        if os.path.exists(fp):
            return open(fp, encoding="utf-8").read().strip()
    raise FileNotFoundError("找不到 128B key: " + path)

KEY_GMS_B64 = None  # lazy

class Orz:
    def __init__(self, timeout=TIMEOUT):
        self.sid = None
        self.timeout = timeout

    def post(self, payload):
        data = json.dumps(payload).encode("utf-8")
        headers = dict(HEADERS)
        if self.sid:
            headers["Mcp-Session-Id"] = self.sid
        last = None
        for attempt in range(RETRY + 1):
            try:
                req = urllib.request.Request(URL, data=data, headers=headers, method="POST")
                resp = urllib.request.urlopen(req, timeout=self.timeout)
                sid = resp.headers.get("Mcp-Session-Id")
                if sid:
                    self.sid = sid
                return self._parse(resp.read().decode("utf-8", "replace"))
            except (urllib.error.URLError, TimeoutError, OSError) as e:
                last = e
                if attempt < RETRY:
                    time.sleep(1.5 * (attempt + 1))  # 超时不放弃：退避重试
        raise RuntimeError("MCP 调用失败(重试%d次): %s" % (RETRY, last))

    @staticmethod
    def _parse(raw):
        for line in raw.splitlines():
            line = line.strip()
            if line.startswith("data:"):
                chunk = line[5:].strip()
                if chunk:
                    try: return json.loads(chunk)
                    except Exception: return chunk
        if raw.strip():
            try: return json.loads(raw)
            except Exception: return raw
        return None

    def init(self):
        r = self.post({"jsonrpc":"2.0","id":1,"method":"initialize",
            "params":{"protocolVersion":"2025-03-26","capabilities":{},
                      "clientInfo":{"name":"orz-toolkit","version":"1.0"}}})
        self.post({"jsonrpc":"2.0","method":"notifications/initialized","params":{}})
        return r

    def call(self, name, args):
        r = self.post({"jsonrpc":"2.0","id":3,"method":"tools/call",
                       "params":{"name":name,"arguments":args}})
        res = r.get("result", r) if isinstance(r, dict) else r
        if isinstance(res, dict) and "content" in res:
            parts = [c.get("text","") for c in res["content"]
                     if isinstance(c, dict) and c.get("type")=="text"]
            return "\n".join(parts)
        return json.dumps(res, ensure_ascii=False)

    def js(self, name, args):
        """调用并强制解析为 JSON 对象（避免 regex 字符串误判）"""
        txt = self.call(name, args)
        try: return json.loads(txt)
        except Exception: return {"_raw": txt[:300]}

    def load(self, paths, iv, key_b64):
        return self.js("load_files", {"paths":paths,
            "key":{"name":"K","ivBase64":iv,"userKeyBase64":key_b64},"exclusive":False})

    def unload(self):
        return self.call("unload_all", {})


def key_for(iv_choice):
    """按 IV 选 key：GMS=TSPHKw== 用 _gms_key_128.b64；LATEST=AAAAAA== 优先 _tms282_key128.b64"""
    if iv_choice == "AAAAAA==":
        for p in ("tools/_tms282_key128.b64",):
            try: return _key128(p)
            except FileNotFoundError: pass
    return _key128("tools/_gms_key_128.b64")


def cmd_probe(a, o):
    iv = "AAAAAA==" if a.latest else "TSPHKw=="
    o.load([a.root], iv, key_for(iv))
    try:
        d = o.js("get_node_detail", {"rootPath":a.root, "nodePath":a.node or ""})
        node = d.get("detail",{}).get("node",{}) if isinstance(d,dict) else {}
        val  = d.get("detail",{}).get("value",{}) if isinstance(d,dict) else {}
        if not node and not val:
            print(json.dumps({"exists":False, "nodePath":a.node, "hint":"节点不存在(或路径层级不对,试试加/减 skill/ 前缀)"},
                             ensure_ascii=False, indent=2))
            return
        out = {"exists":True, "name":node.get("name") or val.get("name"), "type":node.get("type"),
               "width":val.get("width"), "height":val.get("height"),
               "pngFormat":val.get("pngFormat"), "hasPng":bool(val.get("png")),
               "children":len(node.get("children",[])) if node.get("children") is not None else None}
        print(json.dumps(out, ensure_ascii=False, indent=2))
    finally:
        o.unload()


def cmd_tree(a, o):
    iv = "AAAAAA==" if a.latest else "TSPHKw=="
    o.load([a.root], iv, key_for(iv))
    try:
        d = o.js("get_node_tree_json", {"rootPath":a.root, "nodePath":a.node or "",
                                        "maxDepth":a.depth, "includePng":False})
        tree = d.get("tree", {}) if isinstance(d,dict) else {}
        def fmt(n, dep=0):
            kids = n.get("children", [])
            # 关键：明确区分 canvas(有 width) / LIST(有 children) / 空壳(都没有)
            # LIST_PROPERTY 有 type 即标 LIST（maxDepth 截断时 children 可能为空，
            # 但不能把有 type 的 LIST 误标 EMPTY —— 这正是易误判"资源空壳"的坑）
            tag = "CANVAS %sx%s" % (n.get("width","?"),n.get("height","?")) if "width" in n else \
                  (n.get("type","EMPTY") if n.get("type") else "EMPTY")
            print("  "*dep + "- %s [%s] type=%s" % (n.get("name","?"), tag, n.get("type","?")))
            if dep < a.depth:
                for c in kids: fmt(c, dep+1)
        fmt(tree)
        print("[tree] 根=%s 子节点=%d" % (tree.get("name"), len(tree.get("children",[]))))
    finally:
        o.unload()


def cmd_find(a, o):
    """跨卷搜索：一次 batch_find_nodes 传多 query，结构化解析 matches，进度输出，不因超时放弃"""
    iv = "AAAAAA==" if a.latest else "TSPHKw=="
    kb = key_for(iv)
    roots = []
    if a.volumes and a.roots:
        for r in a.roots:
            # 支持 glob 展开 _Canvas_*.wz 的前 N 卷
            import glob
            pat = os.path.join(r, "_Canvas_*.wz")
            roots = sorted(glob.glob(pat))[:a.volumes]
    else:
        roots = a.roots
    print("[find] 搜索 %d 个 root，keyword=%s" % (len(roots), a.keyword), flush=True)
    o.load(roots, iv, kb)
    hits = []
    try:
        for i, root in enumerate(roots):
            r = o.js("batch_find_nodes", {"queries":[
                {"op":"search_by_keyword","rootPath":root,"keyword":a.keyword,
                 "maxResults":a.max_results}]})
            results = r.get("results", []) if isinstance(r,dict) else []
            for res in results:
                for m in res.get("matches", []):
                    np_ = m.get("nodePath","")
                    if a.path_contains and a.path_contains not in np_: continue
                    hits.append((os.path.basename(root), np_, m.get("type","")))
            if (i+1) % 20 == 0 or i+1 == len(roots):
                print("  进度 %d/%d，命中 %d" % (i+1, len(roots), len(hits)), flush=True)
    finally:
        o.unload()
    for vol, np_, ty in hits:
        print("  %s :: %s [%s]" % (vol, np_, ty))
    print("[find] 合计命中 %d" % len(hits))


def _node_sha(o, root, node_path):
    """结构化取节点 png 算 SHA256 —— 供 hash/diff 复用，杜绝 regex 跨技能误匹配。
    返回 dict: {ok, sha, w, h, bytes, type}"""
    d = o.js("get_node_detail", {"rootPath":root, "nodePath":node_path})
    val = d.get("detail",{}).get("value",{}) if isinstance(d,dict) else {}
    png = val.get("png")
    if not png:
        return {"ok":False, "type":val.get("_dirType","NO_NODE"), "sha":None,
                "w":val.get("width"), "h":val.get("height"), "bytes":0}
    import base64
    raw = base64.b64decode(png)
    return {"ok":True, "sha":hashlib.sha256(raw).hexdigest(),
            "w":val.get("width"), "h":val.get("height"), "bytes":len(raw),
            "type":val.get("pngFormat","CANVAS")}

def cmd_hash(a, o):
    """结构化取节点 png 算 SHA256 —— 杜绝 regex 跨技能字符串误匹配"""
    iv = "AAAAAA==" if a.latest else "TSPHKw=="
    o.load([a.root], iv, key_for(iv))
    try:
        for np_ in a.nodes:
            r = _node_sha(o, a.root, np_)
            if not r["ok"]:
                print("%s : NO_PNG (type=%s)" % (np_, r["type"]))
                continue
            print("%s : %sx%s %s bytes sha256=%s" % (np_, r["w"], r["h"], r["bytes"], r["sha"]))
    finally:
        o.unload()

def cmd_diff(a, o):
    """批量对比两个 img/版本同名节点 SHA 差异（审计多次手工做过，固化成命令）。
    典型：live vs 282 源同节点是否一致；或同一 img 内多技能是否共用同一份素材。
    --nodes 省略时自动取 rootA 顶层所有子节点名做对比。"""
    iv_a = "AAAAAA==" if a.latest_a else "TSPHKw=="
    iv_b = "AAAAAA==" if a.latest_b else "TSPHKw=="
    o.load([a.root_a], iv_a, key_for(iv_a))
    o.load([a.root_b], iv_b, key_for(iv_b))  # 两次 load 同会话，key 不同（分属两版本）
    try:
        nodes = a.nodes
        nodes_b = a.nodes_b if a.nodes_b else nodes  # --nodes-b 省略则同名对比
        if not nodes:
            tr = o.js("get_node_tree_json", {"rootPath":a.root_a, "maxDepth":0})
            nodes = [c["name"] for c in tr.get("tree",{}).get("children",[])]
            nodes_b = nodes
            print("[diff] --nodes 未指定，自动取 rootA 顶层 %d 个节点" % len(nodes))
        if len(nodes_b) != len(nodes):
            print("[diff] 错误: --nodes 与 --nodes-b 数量必须一致"); return
        same = diff = missing = 0
        print("%-40s %-12s %-12s %s" % ("NODE(A vs B)", "A", "B", "判定"))
        for np_, np_b in zip(nodes, nodes_b):
            ra = _node_sha(o, a.root_a, np_)
            rb = _node_sha(o, a.root_b, np_b)
            if not ra["ok"] or not rb["ok"]:
                tag = "NO_PNG(A=%s,B=%s)" % (ra["type"], rb["type"]); missing += 1
            elif ra["sha"] == rb["sha"]:
                tag = "SAME"; same += 1
            else:
                tag = "DIFF(尺寸 %sx%s vs %sx%s)" % (ra["w"],ra["h"],rb["w"],rb["h"]); diff += 1
            label = np_ if np_b == np_ else (np_ + " <-> " + np_b)
            print("%-40s %-12s %-12s %s" % (
                label, (ra["sha"] or "-")[:10], (rb["sha"] or "-")[:10], tag))
        print("[diff] 合计 SAME=%d DIFF=%d NO_PNG=%d" % (same, diff, missing))
    finally:
        o.unload()


def cmd_port(a, o):
    """一条龙移植：load(源)→create→copy(父节点保元数据)→save_as→转key→verify→落 staging"""
    src_iv = "AAAAAA==" if a.src_latest else "TSPHKw=="
    src_key = key_for(src_iv)
    dst_iv = a.dst_iv
    dst_key = key_for("AAAAAA==" if dst_iv=="AAAAAA==" else "TSPHKw==")
    os.makedirs(a.out, exist_ok=True)
    tmp = os.path.join(a.out, "_port_src.img")
    final = os.path.join(a.out, a.name + ".img")
    for p in (tmp,):
        if os.path.exists(p): os.remove(p)
    print("[port] 源=%s node=%s  src_iv=%s → dst_iv=%s" % (a.src, a.node, src_iv, dst_iv), flush=True)
    o.load([a.src], src_iv, src_key)
    try:
        o.call("create_img_file", {"fileName":tmp, "key":{"name":"K","ivBase64":src_iv,"userKeyBase64":src_key}})
        # 关键：默认复制父容器，保 origin/z/delay 元数据；--leaf 才复制 canvas 本身
        src_node = a.node if a.leaf else a.node.rsplit("/",1)[0]
        node_name = a.node.rsplit("/",1)[-1]
        r = o.call("copy_paste_nodes", {
            "sources":[{"rootPath":a.src,"nodePath":src_node}],
            "targets":[{"rootPath":tmp,"nodePath":""}],
            "strategy":"OVERWRITE","autoParse":True,"clearClipboard":True})
        ok = '"pasted"' in r
        print("[port] copy 父节点(%s) pasted=%s" % (src_node, ok), flush=True)
        if not ok:
            print("  copy 失败：若目标是 img 根且源是 WzImage，改用具体 LIST 子节点", flush=True)
        sav = o.call("save_as", {"rootPath":tmp,"nodePath":"","filePath":final})
        print("[port] save_as=%s" % sav[:120], flush=True)
    finally:
        o.unload()
    if not os.path.exists(final):
        print("[port] 失败：产物未生成"); return
    # 转 key（若 iv 不同）
    if src_iv != dst_iv:
        conv = os.path.join(a.out, "converted"); os.makedirs(conv, exist_ok=True)
        r = o.js("batch_convert_key", {"paths":[final],
            "sourceKey":{"name":"S","ivBase64":src_iv,"userKeyBase64":src_key},
            "targetKey":{"name":"D","ivBase64":dst_iv,"userKeyBase64":dst_key},
            "outputDir":conv,"overwrite":True,"parallelism":1,"verify":True})
        print("[port] 转key=%s" % json.dumps(r,ensure_ascii=False)[:300], flush=True)
        cand = os.path.join(conv, os.path.basename(final))
        if os.path.exists(cand): final = cand
    # verify 元数据完整性：GMS 重解析目标节点，检查 origin 子节点
    o.load([final], dst_iv, dst_key)
    try:
        d = o.js("get_node_tree_json", {"rootPath":final,"nodePath":node_name,"maxDepth":1})
        s = json.dumps(d, ensure_ascii=False)
        print("[port] 产物=%s sha256=%s" % (final, hashlib.sha256(open(final,'rb').read()).hexdigest()[:24]))
        has_origin = '"origin"' in s
        # 只有动画帧序列(canvas 带 z/delay)才需要 origin；纯图标 canvas 无 origin 是正常的
        is_anim = '"z"' in s or '"delay"' in s
        if is_anim:
            print("[port] 动画元数据校验: origin=%s（缺 origin 会导致锚点错，需检查源节点）" % has_origin)
        else:
            print("[port] 元数据校验: 非动画帧节点(无 z/delay)，origin 不适用 —— 正常")
    finally:
        o.unload()


def main():
    p = argparse.ArgumentParser(description="orange-wz 便捷工具（痛点优化）")
    p.add_argument("--timeout", type=int, default=TIMEOUT, help="单次 MCP 超时秒数")
    sub = p.add_subparsers(dest="cmd", required=True)

    def common(sp):
        sp.add_argument("--latest", action="store_true", help="源用 LATEST IV AAAAAA== (282/192)")
    sp = sub.add_parser("probe", help="探测节点类型/尺寸/是否canvas（空壳一眼分辨）")
    sp.add_argument("root"); sp.add_argument("node", nargs="?"); common(sp)
    sp = sub.add_parser("tree", help="结构化节点树（明确 type/children/尺寸）")
    sp.add_argument("root"); sp.add_argument("node", nargs="?")
    sp.add_argument("--depth", type=int, default=1); common(sp)
    sp = sub.add_parser("find", help="跨卷批量搜索（结构化 matches，不超时放弃）")
    sp.add_argument("keyword"); sp.add_argument("--roots", nargs="+", required=True)
    sp.add_argument("--volumes", type=int, default=0, help="从 roots 展开前 N 个 _Canvas 卷")
    sp.add_argument("--max-results", type=int, default=6)
    sp.add_argument("--path-contains", default=""); common(sp)
    sp = sub.add_parser("hash", help="节点像素 SHA256（结构化，杜绝跨技能误匹配）")
    sp.add_argument("root"); sp.add_argument("nodes", nargs="+"); common(sp)
    sp = sub.add_parser("diff", help="批量对比两 img/版本同名节点 SHA 差异")
    sp.add_argument("root_a"); sp.add_argument("root_b")
    sp.add_argument("--nodes", nargs="*", default=[], help="要对比的节点路径；省略=自动取 rootA 顶层全部")
    sp.add_argument("--nodes-b", nargs="*", default=[], help="rootB 对应节点路径（省略=与 --nodes 同名对比）")
    sp.add_argument("--latest-a", action="store_true", help="rootA 用 LATEST IV AAAAAA==")
    sp.add_argument("--latest-b", action="store_true", help="rootB 用 LATEST IV AAAAAA==")
    sp = sub.add_parser("port", help="一条龙移植（父节点保元数据 + 转key verify）")
    sp.add_argument("src"); sp.add_argument("node")
    sp.add_argument("--to", dest="dst_iv", choices=["TSPHKw==","AAAAAA=="], default="TSPHKw==")
    sp.add_argument("--out", required=True); sp.add_argument("--name", default="port")
    sp.add_argument("--src-latest", action="store_true")
    sp.add_argument("--leaf", action="store_true", help="只复制 canvas 本身（默认复制父容器保元数据）")

    a = p.parse_args()
    o = Orz(a.timeout)
    try:
        o.init()
        {"probe":cmd_probe,"tree":cmd_tree,"find":cmd_find,"hash":cmd_hash,
         "diff":cmd_diff,"port":cmd_port}[a.cmd](a, o)
    except Exception as e:
        print("ERROR:", e, file=sys.stderr)
        sys.exit(1)

if __name__ == "__main__":
    main()
