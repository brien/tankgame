#include "GlbLoader.h"

#define CGLTF_IMPLEMENTATION
#include "../third_party/cgltf/cgltf.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace
{
constexpr std::size_t MaxFileSize = 16 * 1024 * 1024;
constexpr std::size_t MaxVertices = 1024 * 1024;

void Require(bool condition, const std::string& name, const char* message)
{
    if (!condition)
        throw std::runtime_error("GLB '" + name + "': " + message);
}

std::uint32_t ReadWord(const unsigned char* bytes)
{
    return std::uint32_t(bytes[0]) | (std::uint32_t(bytes[1]) << 8) |
        (std::uint32_t(bytes[2]) << 16) | (std::uint32_t(bytes[3]) << 24);
}
}

Geometry GlbLoader::Load(const std::string& filename)
{
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    Require(bool(file), filename, "cannot open file");
    const auto length = file.tellg();
    Require(length > 0 && length <= std::streamoff(MaxFileSize), filename, "invalid file size (limit 16 MiB)");
    std::vector<unsigned char> bytes(static_cast<std::size_t>(length));
    file.seekg(0);
    Require(bool(file.read(reinterpret_cast<char*>(bytes.data()), bytes.size())), filename, "cannot read file");
    return LoadMemory(bytes.data(), bytes.size(), filename);
}

Geometry GlbLoader::LoadMemory(const void* bytes, std::size_t size, const std::string& name)
{
    Require(bytes && size >= 28 && size <= MaxFileSize, name, "invalid file size (limit 16 MiB)");
    const auto* raw = static_cast<const unsigned char*>(bytes);
    Require(ReadWord(raw) == 0x46546c67 && ReadWord(raw + 4) == 2 && ReadWord(raw + 8) == size,
        name, "expected GLB 2.0 with exact declared length");
    // Accept exactly JSON then BIN; check framing before the third-party parser.
    std::size_t offset = 12;
    for (auto type : {0x4e4f534au, 0x004e4942u})
    {
        Require(size - offset >= 8, name, "missing GLB chunk");
        const std::size_t length = ReadWord(raw + offset);
        Require(ReadWord(raw + offset + 4) == type && length % 4 == 0 && length <= size - offset - 8,
            name, "invalid GLB chunk");
        offset += 8 + length;
    }
    Require(offset == size, name, "unexpected trailing GLB chunks");

    cgltf_options options = {};
    options.type = cgltf_file_type_glb;
    cgltf_data* parsed = nullptr;
    const auto result = cgltf_parse(&options, bytes, size, &parsed);
    std::unique_ptr<cgltf_data, decltype(&cgltf_free)> data(parsed, cgltf_free);
    Require(result == cgltf_result_success, name, "cannot parse GLB");
    const auto& d = *data;
    Require(d.asset.version && std::strcmp(d.asset.version, "2.0") == 0 &&
        (!d.asset.min_version || std::strcmp(d.asset.min_version, "2.0") == 0), name, "unsupported asset version");
    Require(!d.extensions_used_count && !d.extensions_required_count && !d.data_extensions_count &&
        !d.asset.extensions_count, name, "extensions are unsupported");
    Require(!d.animations_count && !d.skins_count && !d.materials_count && !d.textures_count &&
        !d.images_count && !d.samplers_count && !d.cameras_count && !d.lights_count,
        name, "animation, skins, materials, textures and cameras/lights are unsupported");
    Require(d.meshes_count == 1 && d.nodes_count == 1 && d.scenes_count == 1 &&
        d.scene == &d.scenes[0] && d.scene->nodes_count == 1 && d.scene->nodes[0] == &d.nodes[0] &&
        !d.scene->extensions_count, name, "expected one default scene, node and mesh");
    const auto& node = d.nodes[0];
    Require(node.mesh == &d.meshes[0] && !node.parent && !node.children_count && !node.skin &&
        !node.weights_count && !node.extensions_count && !node.has_mesh_gpu_instancing,
        name, "unsupported node hierarchy or instancing");
    // Export transforms must be baked. Even explicit identity TRS/matrices are
    // rejected to keep the local-coordinate contract unambiguous.
    Require(!node.has_translation && !node.has_rotation && !node.has_scale && !node.has_matrix,
        name, "node transforms must be baked into geometry");
    const auto& mesh = d.meshes[0];
    Require(mesh.primitives_count == 1 && !mesh.weights_count && !mesh.target_names_count && !mesh.extensions_count,
        name, "expected one static primitive");
    const auto& primitive = mesh.primitives[0];
    Require(primitive.type == cgltf_primitive_type_triangles && !primitive.targets_count &&
        !primitive.material && !primitive.has_draco_mesh_compression && !primitive.extensions_count &&
        !primitive.mappings_count, name, "only uncompressed static TRIANGLES are supported");
    Require(d.buffers_count == 1 && !d.buffers[0].uri && !d.buffers[0].extensions_count &&
        d.bin && d.buffers[0].size <= d.bin_size && d.bin_size - d.buffers[0].size <= 3,
        name, "expected one embedded BIN buffer");
    for (std::size_t i = 0; i < d.buffer_views_count; ++i)
    {
        const auto& view = d.buffer_views[i];
        Require(view.buffer == &d.buffers[0] && !view.has_meshopt_compression && !view.extensions_count,
            name, "unsupported buffer view");
        Require(view.offset <= view.buffer->size && view.size <= view.buffer->size - view.offset,
            name, "buffer view exceeds buffer");
        Require(!view.stride || (view.stride >= 4 && view.stride <= 252 && view.stride % 4 == 0),
            name, "invalid buffer stride");
    }
    for (std::size_t i = 0; i < d.accessors_count; ++i)
    {
        const auto& a = d.accessors[i];
        Require(a.buffer_view && !a.is_sparse && !a.normalized && !a.extensions_count,
            name, "sparse, normalized or missing-buffer accessors are unsupported");
        const std::size_t width = cgltf_calc_size(a.type, a.component_type);
        const std::size_t component = cgltf_component_size(a.component_type);
        Require(width && component && a.count && a.count <= MaxVertices && a.stride >= width,
            name, "invalid accessor size/count/stride");
        const auto& view = *a.buffer_view;
        Require(a.offset <= view.size && width <= view.size - a.offset &&
            a.count - 1 <= (view.size - a.offset - width) / a.stride,
            name, "accessor exceeds buffer view");
        Require(a.offset % component == 0 && view.offset % component == 0 && a.stride % component == 0,
            name, "misaligned accessor");
    }
    Require(primitive.attributes_count == 3, name, "POSITION, NORMAL and TEXCOORD_0 are required exclusively");
    const cgltf_accessor* attributes[3] = {};
    for (std::size_t i = 0; i < primitive.attributes_count; ++i)
    {
        const auto& attr = primitive.attributes[i];
        const int slot = attr.type == cgltf_attribute_type_position ? 0 :
            attr.type == cgltf_attribute_type_normal ? 1 : attr.type == cgltf_attribute_type_texcoord ? 2 : -1;
        Require(slot >= 0 && attr.index == 0, name, "unsupported attribute");
        Require(!attributes[slot], name, "duplicate attribute");
        attributes[slot] = attr.data;
        Require(attr.data && attr.data->component_type == cgltf_component_type_r_32f &&
            attr.data->type == (slot == 2 ? cgltf_type_vec2 : cgltf_type_vec3),
            name, "attributes must be float32 VEC3/VEC2");
    }
    const auto count = attributes[0]->count;
    Require(attributes[1]->count == count && attributes[2]->count == count, name, "attribute count mismatch");
    const auto* indices = primitive.indices;
    if (indices)
        Require(indices->type == cgltf_type_scalar &&
            (indices->component_type == cgltf_component_type_r_8u ||
             indices->component_type == cgltf_component_type_r_16u ||
             indices->component_type == cgltf_component_type_r_32u) &&
            !indices->buffer_view->stride, name, "indices must be packed unsigned scalars");
    const auto outputCount = indices ? indices->count : count;
    Require(outputCount % 3 == 0, name, "incomplete triangle");
    // Never call load_buffers: external filesystem/network resources are forbidden.
    data->buffers[0].data = const_cast<void*>(d.bin);
    Require(cgltf_validate(data.get()) == cgltf_result_success, name, "invalid GLB data");

    std::vector<GeometryVertex> vertices(count);
    for (std::size_t i = 0; i < count; ++i)
    {
        float p[3], n[3], uv[2];
        Require(cgltf_accessor_read_float(attributes[0], i, p, 3) &&
            cgltf_accessor_read_float(attributes[1], i, n, 3) &&
            cgltf_accessor_read_float(attributes[2], i, uv, 2), name, "cannot read vertex");
        for (float value : {p[0], p[1], p[2], n[0], n[1], n[2], uv[0], uv[1]})
            Require(std::isfinite(value), name, "non-finite vertex attribute");
        const double normalLength = double(n[0])*n[0] + double(n[1])*n[1] + double(n[2])*n[2];
        Require(std::abs(normalLength - 1.0) <= 0.001, name, "normal must have unit length");
        vertices[i] = {p[0], p[1], p[2], uv[0], uv[1], n[0], n[1], n[2], 1, 1, 1};
    }
    Geometry geometry;
    geometry.topology = PrimitiveTopology::TRIANGLES;
    geometry.hasNormals = geometry.hasTextureCoordinates = true;
    geometry.vertices.reserve(outputCount);
    for (std::size_t i = 0; i < outputCount; ++i)
    {
        const auto index = indices ? cgltf_accessor_read_index(indices, i) : i;
        Require(index < count, name, "index exceeds vertex count");
        geometry.vertices.push_back(vertices[index]);
    }
    return geometry;
}
