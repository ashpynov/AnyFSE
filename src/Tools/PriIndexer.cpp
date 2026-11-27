// PRI layout and schema checksum derived from Microsoft WindowsAppSDK MRT Core.
// Copyright (c) Microsoft Corporation and Contributors (MRT Core format and checksum code).
// MIT License; see the repository LICENSE.

#include "PriIndexer.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <fstream>
#include <limits>
#include <map>
#include <stdexcept>
#include "Unicode.hpp"

static constexpr char FileMagic[] = "mrm_pri2";
static constexpr char DecisionSection[] = "[mrm_decn_info]";
static constexpr char DescriptorSection[] = "[mrm_pridescex]";
static constexpr char SchemaSection[] = "[mrm_hschema]  ";
static constexpr char MapSection[] = "[mrm_res_map2_]";
static constexpr wchar_t FilesScope[] = L"Files";
static constexpr wchar_t UniqueNamePrefix[] = L"ms-appx://";
static constexpr wchar_t Unplated[] = L"UNPLATED";
static constexpr wchar_t LightUnplated[] = L"LIGHTUNPLATED";
static constexpr std::uint32_t SectionEnd = 0xdef5fade;
static constexpr std::uint32_t FileEnd = 0xdefffade;
static constexpr std::uint32_t CrcPolynomial = 0xedb88320;
static constexpr std::uint16_t MaxEntries = 0x7ffe;
static constexpr std::uint16_t AlternateFormPriority = 100;

namespace AnyFSE::Tools::PriIndexer
{
    typedef std::vector<std::uint8_t> Bytes;

    static std::uint16_t U16(std::size_t value)
    {
        if (value > (std::numeric_limits<std::uint16_t>::max)())
            throw std::length_error("PRI 16-bit field overflow");
        return static_cast<std::uint16_t>(value);
    }

    static std::uint32_t U32(std::size_t value)
    {
        if (value > (std::numeric_limits<std::uint32_t>::max)())
            throw std::length_error("PRI 32-bit field overflow");
        return static_cast<std::uint32_t>(value);
    }

    struct Buffer
    {
        Bytes Data;
        void Byte(std::uint8_t value) { Data.push_back(value); }
        void Word(std::size_t value)
        {
            const std::uint16_t word = U16(value);
            Byte(static_cast<std::uint8_t>(word));
            Byte(static_cast<std::uint8_t>(word >> 8));
        }
        void Dword(std::size_t value)
        {
            const std::uint32_t dword = U32(value);
            Word(dword & 0xffff);
            Word(dword >> 16);
        }
        void Append(const Bytes &bytes) { Data.insert(Data.end(), bytes.begin(), bytes.end()); }
        void Text(const std::wstring &text)
        {
            for (const wchar_t character : text)
                Word(static_cast<std::uint16_t>(character));
            Word(0);
        }
        void Tag(const char *text, std::size_t size)
        {
            std::size_t index = 0;
            while (index < size && text[index])
                Byte(static_cast<std::uint8_t>(text[index++]));
            while (index++ < size)
                Byte(0);
        }
        void Align(std::size_t alignment) { while (Data.size() % alignment) Byte(0); }
        void PatchDword(std::size_t offset, std::size_t value)
        {
            const std::uint32_t dword = U32(value);
            for (std::size_t index = 0; index < 4; ++index)
                Data.at(offset + index) = static_cast<std::uint8_t>(dword >> (index * 8));
        }
    };

    struct Resource
    {
        std::wstring Name;
        std::array<std::wstring, 3> Paths;
        std::vector<std::uint16_t> Forms;
        std::uint16_t Decision = 0;
    };

    static std::vector<Resource> Prepare(const std::vector<PngResource> &resources)
    {
        std::map<std::wstring, Resource> grouped;
        for (const PngResource &input : resources)
        {
            const std::wstring name = std::filesystem::path(input.Name).generic_wstring();
            std::filesystem::path path(input.Path);
            const std::size_t form = static_cast<std::size_t>(input.Form);
            Resource &resource = grouped[Unicode::to_lower(name)];
            if (resource.Name.empty())
                resource.Name = name;
            resource.Paths[form] = path.make_preferred().wstring();
        }
        std::vector<Resource> result;
        for (const std::pair<const std::wstring, Resource> &entry : grouped)
        {
            result.push_back(entry.second);
        }
        return result;
    }

    static std::uint32_t Crc(std::uint32_t previous, const Bytes &bytes)
    {
        std::uint32_t crc = ~previous;
        for (const std::uint8_t byte : bytes)
        {
            crc ^= byte;
            for (int bit = 0; bit < 8; ++bit)
                crc = (crc >> 1) ^ ((crc & 1) ? CrcPolynomial : 0);
        }
        return ~crc;
    }

    static std::uint32_t ChecksumNumber(std::uint32_t crc, std::uint32_t value)
    {
        Buffer buffer;
        buffer.Dword(value);
        return Crc(crc, buffer.Data);
    }

    static std::uint32_t ChecksumString(std::uint32_t crc, const std::wstring &value)
    {
        Buffer buffer;
        buffer.Text(Unicode::to_lower(value));
        return Crc(ChecksumNumber(crc, U32(buffer.Data.size())), buffer.Data);
    }

    static std::uint32_t ChecksumPool(std::uint32_t crc, const std::vector<std::wstring> &names)
    {
        // A null atom-pool description is checksummed as two zero DWORDs, not an empty string.
        crc = ChecksumNumber(ChecksumNumber(crc, 0), 0);
        crc = ChecksumNumber(ChecksumNumber(crc, 1), U32(names.size()));
        for (const std::wstring &name : names)
            crc = ChecksumString(crc, name);
        return crc;
    }

    struct Node
    {
        std::wstring Name;
        std::wstring Path;
        std::size_t Parent = 0;
        std::size_t Index = 0;
        std::size_t Payload = 0;
        bool Scope = true;
        std::map<std::wstring, std::size_t> Children;
    };

    static Buffer Schema(const std::wstring &packageName, const std::vector<Resource> &resources)
    {
        std::vector<Node> nodes(1);
        std::vector<std::wstring> scopes(1);
        std::vector<std::wstring> items;
        for (const Resource &resource : resources)
        {
            const std::wstring path = std::wstring(FilesScope) + L"/" + resource.Name;
            std::size_t parent = 0;
            std::size_t start = 0;
            while (start < path.size())
            {
                const std::size_t end = path.find(L'/', start);
                const bool scope = end != std::wstring::npos;
                const std::wstring name = path.substr(start, scope ? end - start : end);
                const std::wstring key = Unicode::to_lower(name);
                const std::map<std::wstring, std::size_t>::const_iterator found = nodes[parent].Children.find(key);
                if (found != nodes[parent].Children.end())
                {
                    parent = found->second;
                    if (!nodes[parent].Scope || !scope)
                        throw std::invalid_argument("PNG resource name conflicts with a scope");
                }
                else
                {
                    Node node;
                    node.Name = name;
                    node.Parent = parent;
                    node.Path = nodes[parent].Path.empty() ? name : nodes[parent].Path + L"/" + name;
                    node.Scope = scope;
                    node.Payload = scope ? scopes.size() : items.size();
                    if (scope) scopes.push_back(node.Path); else items.push_back(node.Path);
                    const std::size_t index = nodes.size();
                    nodes[parent].Children.emplace(key, index);
                    nodes.push_back(std::move(node));
                    parent = index;
                }
                if (!scope) break;
                start = end + 1;
            }
        }
        if (nodes.size() > MaxEntries)
            throw std::length_error("Too many PNG resource path nodes");
        // Breadth-first order makes every scope's children contiguous in the node table.
        std::vector<std::size_t> order{ 0 };
        for (std::size_t index = 0; index < order.size(); ++index)
        {
            nodes[order[index]].Index = index;
            for (const std::pair<const std::wstring, std::size_t> &child : nodes[order[index]].Children)
                order.push_back(child.second);
        }
        Buffer names;
        names.Text(L"");
        Buffer nameNodes;
        std::vector<Buffer> scopeEntries(scopes.size());
        std::vector<std::uint16_t> itemEntries(items.size());
        std::size_t longest = 0;
        for (const std::size_t index : order)
        {
            const Node &node = nodes[index];
            const std::size_t offset = index == 0 ? 0 : names.Data.size() / 2;
            if (offset > 0xfffff)
                throw std::length_error("PRI name pool overflow");
            if (index != 0) names.Text(node.Name);
            longest = (std::max)(longest, node.Path.size());
            nameNodes.Word(nodes[node.Parent].Index);
            nameNodes.Word(node.Path.size());
            nameNodes.Word(node.Name.empty() ? 0 : Unicode::to_upper(node.Name).front());
            nameNodes.Byte(static_cast<std::uint8_t>(node.Name.size()));
            nameNodes.Byte(static_cast<std::uint8_t>((node.Scope ? 0x10 : 0) | (offset >> 16)));
            nameNodes.Word(offset & 0xffff);
            nameNodes.Word(node.Payload);
            if (node.Scope)
            {
                Buffer &entry = scopeEntries[node.Payload];
                entry.Word(node.Index);
                entry.Word(node.Children.size());
                entry.Word(node.Children.empty() ? 0 : nodes[node.Children.begin()->second].Index);
                entry.Word(0);
            }
            else itemEntries[node.Payload] = U16(node.Index);
        }
        Buffer hierarchy;
        hierarchy.Word(longest);
        hierarchy.Word(0);
        hierarchy.Dword(nodes.size());
        hierarchy.Dword(scopes.size());
        hierarchy.Dword(items.size());
        hierarchy.Dword(names.Data.size() / 2);
        hierarchy.Dword(0); // cbTotal
        hierarchy.Append(nameNodes.Data);
        for (const Buffer &entry : scopeEntries) hierarchy.Append(entry.Data);
        for (const std::uint16_t entry : itemEntries) hierarchy.Word(entry);
        hierarchy.Append(names.Data);
        hierarchy.Align(4);
        hierarchy.PatchDword(20, hierarchy.Data.size());

        const std::wstring uniqueName = std::wstring(UniqueNamePrefix) + packageName + L"/";
        std::uint32_t checksum = ChecksumString(ChecksumString(0, uniqueName), packageName);
        checksum = ChecksumPool(ChecksumPool(ChecksumNumber(checksum, 1), scopes), items);
        Buffer schema;
        schema.Word(1);
        schema.Word(uniqueName.size() + 1);
        schema.Word(packageName.size() + 1);
        schema.Word(0);
        schema.Word(1); schema.Word(0); // major, minor
        schema.Dword(0); // checksum type
        schema.Dword(checksum);
        schema.Dword(scopes.size());
        schema.Dword(items.size());
        schema.Text(uniqueName);
        schema.Text(packageName);
        schema.Align(4);
        schema.Append(hierarchy.Data);
        return schema;
    }

    static Buffer Decisions(std::vector<Resource> &resources)
    {
        std::array<std::uint16_t, 3> formSets{};
        std::vector<std::wstring> forms(1);
        for (const std::size_t form : { std::size_t(1), std::size_t(2) })
        {
            const bool used = std::any_of(resources.begin(), resources.end(), [form](const Resource &r) { return !r.Paths[form].empty(); });
            if (used)
            {
                formSets[form] = U16(forms.size());
                forms.push_back(form == 1 ? Unplated : LightUnplated);
            }
        }
        std::vector<std::uint16_t> references{ 0 };
        Buffer sets;
        sets.Word(0); sets.Word(0);
        for (std::size_t index = 1; index < forms.size(); ++index)
        {
            sets.Word(references.size()); sets.Word(1);
            references.push_back(U16(index));
        }
        Buffer decisions;
        decisions.Word(0); decisions.Word(0); // decision 0: empty
        decisions.Word(0); decisions.Word(1); // decision 1: default
        std::map<std::vector<std::uint16_t>, std::uint16_t> indexes{ { { 0 }, 1 } };
        std::size_t decisionCount = 2;
        for (Resource &resource : resources)
        {
            // Distinct AlternateForm values are mutually exclusive. Keep default last.
            if (!resource.Paths[2].empty()) resource.Forms.push_back(formSets[2]);
            if (!resource.Paths[1].empty()) resource.Forms.push_back(formSets[1]);
            resource.Forms.push_back(0);
            const std::map<std::vector<std::uint16_t>, std::uint16_t>::const_iterator found = indexes.find(resource.Forms);
            if (found != indexes.end()) resource.Decision = found->second;
            else
            {
                resource.Decision = U16(decisionCount++);
                indexes.emplace(resource.Forms, resource.Decision);
                decisions.Word(references.size()); decisions.Word(resource.Forms.size());
                references.insert(references.end(), resource.Forms.begin(), resource.Forms.end());
            }
        }
        Buffer qualifiers;
        Buffer baseQualifiers;
        Buffer literals;
        literals.Text(L"");
        for (std::size_t index = 0; index < forms.size(); ++index)
        {
            qualifiers.Word(index); qualifiers.Word(index ? AlternateFormPriority : 0);
            qualifiers.Word(0); qualifiers.Word(0);
            baseQualifiers.Word(index ? 2 : 0); // WinCore qualifier-name pool
            baseQualifiers.Word(index ? 7 : 0); // AlternateForm
            baseQualifiers.Word(0); baseQualifiers.Word(index ? 10 : 1); // Match / True operators
            baseQualifiers.Dword(index ? literals.Data.size() / 2 : 0);
            if (index) literals.Text(forms[index]);
        }
        Buffer result;
        result.Word(forms.size()); result.Word(forms.size()); result.Word(forms.size());
        result.Word(decisionCount); result.Word(references.size()); result.Word(literals.Data.size() / 2);
        result.Append(decisions.Data); result.Append(sets.Data);
        result.Append(qualifiers.Data); result.Append(baseQualifiers.Data);
        for (const std::uint16_t reference : references) result.Word(reference);
        result.Append(literals.Data);
        return result;
    }

    static Buffer Map(const std::vector<Resource> &resources)
    {
        Buffer items;
        Buffer values;
        Buffer paths;
        std::size_t candidateCount = 0;
        for (const Resource &resource : resources)
        {
            items.Word(resource.Decision); items.Word(candidateCount);
            const std::array<std::size_t, 3> order{ 2, 1, 0 };
            for (const std::size_t form : order)
            {
                if (resource.Paths[form].empty()) continue;
                values.Byte(0); // inline UTF-16 path
                values.Byte(0); // first (and only) resource value type
                values.Word((resource.Paths[form].size() + 1) * 2);
                values.Dword(paths.Data.size());
                paths.Text(resource.Paths[form]);
                ++candidateCount;
            }
        }
        Buffer map;
        map.Word(0); map.Word(0); // file-global WinCore environment
        map.Word(2); map.Word(0); // schema section, no external schema
        map.Word(0); map.Word(1); // decision section, one resource value type
        map.Word(1); map.Word(1); map.Word(resources.size()); map.Word(0);
        map.Dword(candidateCount); map.Dword(paths.Data.size()); map.Dword(0);
        map.Dword(4); map.Dword(1); // full atom: environment pool 4, UTF-16 Path index 1
        map.Word(0); map.Word(0); // directory: schema item 0, range 0
        map.Word(resources.size()); map.Word(0); // one contiguous range
        map.Append(items.Data); map.Append(values.Data); map.Append(paths.Data);
        return map;
    }

    static Bytes Build(const std::wstring &packageName, const std::vector<PngResource> &input)
    {
        std::vector<Resource> resources = Prepare(input);
        const Buffer decision = Decisions(resources);
        const Buffer schema = Schema(packageName, resources);
        const Buffer map = Map(resources);
        Buffer descriptor;
        descriptor.Word(2); descriptor.Word(0xffff); // deployment-mergeable; no included-files section
        descriptor.Word(0); descriptor.Word(1); descriptor.Word(1); descriptor.Word(1);
        descriptor.Word(3); descriptor.Word(0); descriptor.Word(0); descriptor.Word(0);
        descriptor.Word(2); descriptor.Word(0); descriptor.Word(3);
        const std::array<const char *, 4> tags{ DecisionSection, DescriptorSection, SchemaSection, MapSection };
        const std::array<Buffer, 4> payloads{ decision, descriptor, schema, map };
        std::array<Buffer, 4> sections;
        Buffer toc;
        std::size_t offset = 0;
        for (std::size_t index = 0; index < sections.size(); ++index)
        {
            Buffer &section = sections[index];
            const std::size_t size = 32 + ((payloads[index].Data.size() + 7) / 8) * 8 + 8;
            section.Tag(tags[index], 16);
            section.Dword(0); section.Word(0); section.Word(0); section.Dword(size); section.Dword(0);
            section.Append(payloads[index].Data); section.Align(8);
            section.Dword(SectionEnd); section.Dword(size);
            toc.Tag(tags[index], 16);
            toc.Word(0); toc.Word(0); toc.Dword(0); toc.Dword(offset); toc.Dword(size);
            offset += size;
        }
        Buffer result;
        const std::size_t total = 32 + toc.Data.size() + offset + 16;
        result.Tag(FileMagic, 8);
        result.Word(0); result.Word(1); result.Dword(total);
        result.Dword(32); result.Dword(32 + toc.Data.size());
        result.Word(sections.size()); result.Word(1); result.Dword(0);
        result.Append(toc.Data);
        for (const Buffer &section : sections) result.Append(section.Data);
        result.Dword(FileEnd); result.Dword(total); result.Tag(FileMagic, 8);
        return result.Data;
    }

    void Write(const std::filesystem::path &output, const std::wstring &packageName, const std::vector<PngResource> &resources)
    {
        const Bytes data = Build(packageName, resources);
        std::ofstream stream;
        stream.exceptions(std::ios::failbit | std::ios::badbit);
        stream.open(output, std::ios::binary | std::ios::trunc);
        stream.write(reinterpret_cast<const char *>(data.data()), static_cast<std::streamsize>(data.size()));
        stream.close();
    }
}
