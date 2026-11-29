//////////////////////////////////////////////////////////////////////////////
// NoLifeNx - Part of the NoLifeStory project                               //
// Copyright © 2013 Peter Atashian                                          //
//                                                                          //
// This program is free software: you can redistribute it and/or modify     //
// it under the terms of the GNU Affero General Public License as           //
// published by the Free Software Foundation, either version 3 of the       //
// License, or (at your option) any later version.                          //
//                                                                          //
// This program is distributed in the hope that it will be useful,          //
// but WITHOUT ANY WARRANTY; without even the implied warranty of           //
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the            //
// GNU Affero General Public License for more details.                      //
//                                                                          //
// You should have received a copy of the GNU Affero General Public License //
// along with this program.  If not, see <http://www.gnu.org/licenses/>.    //
//////////////////////////////////////////////////////////////////////////////

#include "node_impl.hpp"
#include "file_impl.hpp"
#include "bitmap.hpp"
#include "audio.hpp"
#include "wz.hpp"
#include <cstring>
#include <stdexcept>
#include <vector>
#include <sstream>

namespace nl {
    node::node(node const & o) :
        m_data(o.m_data), m_file(o.m_file) {}
    node::node(data const * d, file::data const * f) :
        m_data(d), m_file(f) {}
    node node::begin() const {
        if (!m_data)
            return {nullptr, m_file};
        return {m_file->node_table + m_data->children, m_file};
    }
    node node::end() const {
        if (!m_data)
            return {nullptr, m_file};
        return {m_file->node_table + m_data->children + m_data->num, m_file};
    }
    node node::operator*() const {
        return *this;
    }
    node & node::operator++() {
        ++m_data;
        return *this;
    }
    node node::operator++(int) {
        return {m_data++, m_file};
    }
    bool node::operator==(node const & o) const {
        return m_data == o.m_data;
    }
    bool node::operator!=(node const & o) const {
        return m_data != o.m_data;
    }
    bool node::operator<(node const & o) const {
        return m_data < o.m_data;
    }
    std::string operator+(std::string s, node n) {
        return s + n.get_string();
    }
    std::string operator+(char const * s, node n) {
        return s + n.get_string();
    }
    std::string operator+(node n, std::string s) {
        return n.get_string() + s;
    }
    std::string operator+(node n, char const * s) {
        return n.get_string() + s;
    }
    node node::operator[](unsigned int n) const {
        return operator[](std::to_string(n));
    }
    node node::operator[](signed int n) const {
        return operator[](std::to_string(n));
    }
    node node::operator[](unsigned long n) const {
        return operator[](std::to_string(n));
    }
    node node::operator[](signed long n) const {
        return operator[](std::to_string(n));
    }
    node node::operator[](unsigned long long n) const {
        return operator[](std::to_string(n));
    }
    node node::operator[](signed long long n) const {
        return operator[](std::to_string(n));
    }
    node node::operator[](std::string const & o) const {
        return get_child(o.c_str(), static_cast<uint16_t>(o.length()));
    }
    node node::operator[](char const * o) const {
        return get_child(o, static_cast<uint16_t>(std::strlen(o)));
    }
    node node::operator[](node const & o) const {
        return operator[](o.get_string());
    }
    // WZ 的 int 节点是 32 位有符号值。底层 ireal 以零扩展的 uint64 存储
    // （负数如 -444 存成 4294966852），若直接 (short)get_integer() 只取低 16 位
    // 会得到 +11332 之类的大正数，把负坐标（自由市场等延伸到负空间的地图）整个
    // 甩到屏幕外——表现为传送光圈错位、隐藏门用不了、负坐标 NPC 点不到。
    // 原生语义是先按 32 位符号扩展、再截断到目标宽度，故这里先落到 int32/uint32。
    node::operator unsigned char() const {
        return static_cast<unsigned char>(static_cast<uint32_t>(get_integer()));
    }
    node::operator signed char() const {
        return static_cast<signed char>(static_cast<int32_t>(get_integer()));
    }
    node::operator unsigned short() const {
        return static_cast<unsigned short>(static_cast<uint32_t>(get_integer()));
    }
    node::operator signed short() const {
        return static_cast<signed short>(static_cast<int32_t>(get_integer()));
    }
    node::operator unsigned int() const {
        return static_cast<unsigned int>(get_integer());
    }
    node::operator signed int() const {
        return static_cast<signed int>(get_integer());
    }
    node::operator unsigned long() const {
        return static_cast<unsigned long>(get_integer());
    }
    node::operator signed long() const {
        return static_cast<signed long>(get_integer());
    }
    node::operator unsigned long long() const {
        return static_cast<unsigned long long>(get_integer());
    }
    node::operator signed long long() const {
        return static_cast<signed long long>(get_integer());
    }
    node::operator float() const {
        return static_cast<float>(get_real());
    }
    node::operator double() const {
        return static_cast<double>(get_real());
    }
    node::operator long double() const {
        return static_cast<long double>(get_real());
    }
    node::operator std::string() const {
        return get_string();
    }
    node::operator vector2i() const {
        return get_vector();
    }
    node::operator bitmap() const {
        return get_bitmap();
    }
    node::operator audio() const {
        return get_audio();
    }
    node::operator bool() const {
        return m_data ? true : false;
    }
    int64_t node::get_integer(int64_t def) const {
        if (!m_data)
            return def;
        switch (m_data->type) {
        case type::none:
        case type::vector:
        case type::bitmap:
        case type::audio:
            return def;
        case type::integer:
            return to_integer();
        case type::real:
            return static_cast<int64_t>(to_real());
        case type::string:
            {
                // 2026-11-28：WZ string 节点内容未必是合法数字（空串/路径/UOL），
                // 无保护的 std::stoll 会抛 invalid_argument，导致读取该节点的
                // UI 构造失败（实测大地图 emplace 崩溃链）。与 none/vector 等
                // 分支一致：解析失败返回默认值，不抛异常。
                try {
                    size_t pos = 0;
                    long long v = std::stoll(to_string(), &pos);
                    return static_cast<int64_t>(v);
                } catch (...) {
                    return def;
                }
            }
        default:
            throw std::runtime_error("Unknown node type");
        }
    }
    double node::get_real(double def) const {
        if (!m_data)
            return def;
        switch (m_data->type) {
        case type::none:
        case type::vector:
        case type::bitmap:
        case type::audio:
            return def;
        case type::integer:
            return static_cast<double>(to_integer());
        case type::real:
            return to_real();
        case type::string:
            // 2026-11-28：同 get_integer，string 可能是非数字内容；stod 无保护
            // 会抛 invalid_argument，统一返回默认值。
            try {
                size_t pos = 0;
                double v = std::stod(to_string(), &pos);
                return v;
            } catch (...) {
                return def;
            }
        default:
            throw std::runtime_error("Unknown node type");
        }
    }
    std::string node::get_string(std::string def) const {
        if (!m_data)
            return def;
        switch (m_data->type) {
        case type::none:
        case type::vector:
        case type::bitmap:
        case type::audio:
            return def;
        case type::integer:
            return std::to_string(to_integer());
        case type::real:
            return std::to_string(to_real());
        case type::string:
            return to_string();
        default:
            throw std::runtime_error("Unknown node type");
        }
    }
    vector2i node::get_vector(vector2i def) const {
        if (m_data && m_data->type == type::vector)
            return to_vector();
        return def;
    }
    bitmap node::get_bitmap() const {
        if (m_data && m_data->type == type::bitmap &&
            (m_file->wz || m_file->header->bitmap_count))
            return to_bitmap();
        return {nullptr, 0, 0};
    }
    audio node::get_audio() const {
        if (m_data && m_data->type == type::audio &&
            (m_file->wz || m_file->header->audio_count))
            return to_audio();
        return {nullptr, 0};
    }
    bool node::get_bool() const {
        return m_data && m_data->type == type::integer && to_integer() ? true : false;
    }
    bool node::get_bool(bool def) const {
        return m_data && m_data->type == type::integer ? to_integer() ? true : false : def;
    }
    int32_t node::x() const {
        return m_data && m_data->type == type::vector ? m_data->vector[0] : 0;
    }
    int32_t node::y() const {
        return m_data && m_data->type == type::vector ? m_data->vector[1] : 0;
    }
    std::string node::name() const {
        if (!m_data)
            return {};
        if (m_file->wz)
            return m_file->wz->get_string(m_data->name);
        auto const s = reinterpret_cast<char const *>(m_file->base)
            + m_file->string_table[m_data->name];
        return {s + 2, *reinterpret_cast<uint16_t const *>(s)};
    }
    size_t node::size() const {
        return m_data ? m_data->num : 0u;
    }
    node::type node::data_type() const {
        return m_data ? m_data->type : type::none;
    }
    node node::get_child(char const * const o, uint16_t const l) const {
        if (!m_data)
            return {nullptr, m_file};
        if (m_file->wz) {
            auto const parent = static_cast<uint32_t>(m_data - m_file->node_table);
            auto const child = m_file->wz->find_child(parent, o, l);
            return child ? node{m_file->node_table + child, m_file}
                : node{nullptr, m_file};
        }
        // [SAFETY] 内存后端（img/wz）必须经由 m_file->wz 导航；若走到此分支说明
        // wz 未绑定或 node_table/base 未就绪，避免以 NULL base 做指针运算导致 AV。
        if (!m_file->base || !m_file->node_table || !m_file->string_table)
            return {nullptr, m_file};
        auto p = m_file->node_table + m_data->children;
        auto n = m_data->num;
        auto const b = reinterpret_cast<const char *>(m_file->base);
        auto const t = m_file->string_table;
        for (;;) {
            if (!n)
                return {nullptr, m_file};
            auto const n2 = static_cast<decltype(n)>(n >> 1);
            auto const p2 = p + n2;
            auto const sl = b + t[p2->name];
            auto const l1 = *reinterpret_cast<uint16_t const *>(sl);
            auto const s = reinterpret_cast<uint8_t const *>(sl + 2);
            auto const os = reinterpret_cast<uint8_t const *>(o);
            bool z = false;
            auto const len = l1 < l ? l1 : l;
            for (auto i = 0U; i < len; ++i) {
                if (s[i] > os[i]) {
                    n = n2;
                    z = true;
                    break;
                } else if (s[i] < os[i]) {
                    p = p2 + 1;
                    n -= n2 + 1;
                    z = true;
                    break;
                }
            }
            if (z)
                continue;
            else if (l1 < l)
                p = p2 + 1, n -= n2 + 1;
            else if (l1 > l)
                n = n2;
            else
                return {p2, m_file};
        }
    }
    int64_t node::to_integer() const {
        return m_data->ireal;
    }
    double node::to_real() const {
        return m_data->dreal;
    }
    std::string node::to_string() const {
        if (m_file->wz)
            return m_file->wz->get_string(m_data->string);
        auto const s = reinterpret_cast<char const *>(m_file->base)
            + m_file->string_table[m_data->string];
        return {s + 2, *reinterpret_cast<uint16_t const *>(s)};
    }
    vector2i node::to_vector() const {
        return {m_data->vector[0], m_data->vector[1]};
    }
    bitmap node::to_bitmap() const {
        if (m_file->wz) {
            auto owner = m_file->wz;
            auto bitmap_id = m_data->bitmap.index;
            auto width = m_data->bitmap.width;
            auto height = m_data->bitmap.height;
            auto const node_id = static_cast<uint32_t>(m_data - m_file->node_table);
            owner->resolve_bitmap(node_id, owner, bitmap_id, width, height);
            return {owner, bitmap_id, width, height};
        }
        return {reinterpret_cast<char const *>(m_file->base)
            + m_file->bitmap_table[m_data->bitmap.index],
            m_data->bitmap.width, m_data->bitmap.height};
    }
    audio node::to_audio() const {
        if (m_file->wz)
            return {m_file->wz->get_audio(m_data->audio.index),
                m_data->audio.length};
        return {reinterpret_cast<char const *>(m_file->base)
            + m_file->audio_table[m_data->audio.index],
            m_data->audio.length};
    }
    node node::root() const {
        return {m_file->node_table, m_file};
    }
    node node::resolve(std::string path) const {
        std::istringstream stream(path);
        std::vector<std::string> parts;
        std::string segment;
        while (std::getline(stream, segment, '/'))
            parts.push_back(segment);
        auto n = *this;
        for (auto & part : parts) {
            n = n[part];
        }
        return n;
    }
}
