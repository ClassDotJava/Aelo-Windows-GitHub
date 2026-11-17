// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigimport.h"

#include "fsyspath.h"
#include "llfile.h"
#include "lljoint.h"
#include "glm/gtc/matrix_transform.hpp"

#include <stdexcept>

namespace RPRigPreview
{
namespace
{
namespace json = boost::json;
constexpr std::size_t maxFile = 48 * 1024 * 1024;
constexpr std::size_t maxJson = 2 * 1024 * 1024;
constexpr std::size_t maxVertices = 250000;
constexpr std::size_t maxIndices = 900000;
constexpr std::size_t maxNodes = 2048;
constexpr std::size_t maxSurfaces = 96;

class ImportError final : public std::runtime_error
{
public:
    using std::runtime_error::runtime_error;
};

void require(bool valid, const char* reason)
{
    if (!valid) throw ImportError(reason);
}

const json::value& field(const json::object& object, const char* key)
{
    if (const auto* value = object.if_contains(key)) return *value;
    throw ImportError("A required GLB field is missing.");
}

const json::array& array(const json::object& object, const char* key)
{
    static const json::array empty;
    if (const auto* value = object.if_contains(key)) return value->as_array();
    return empty;
}

std::size_t number(const json::value& value, std::size_t limit)
{
    if (value.is_int64() && value.as_int64() >= 0 && static_cast<std::uint64_t>(value.as_int64()) <= limit)
        return static_cast<std::size_t>(value.as_int64());
    if (value.is_uint64() && value.as_uint64() <= limit)
        return static_cast<std::size_t>(value.as_uint64());
    throw ImportError("A GLB index or size exceeds its permitted range.");
}

std::size_t sizeField(const json::object& object, const char* key, std::size_t fallback, std::size_t limit)
{
    if (const auto* value = object.if_contains(key)) return number(*value, limit);
    return fallback;
}

template <typename T>
T read(const char* data)
{
    T value;
    std::memcpy(&value, data, sizeof(T));
    return value;
}

float scalar(const json::value& value)
{
    const double f = value.to_number<double>();
    require(std::isfinite(f) && std::abs(f) < 1000000.0, "A GLB transform has an invalid value.");
    return static_cast<float>(f);
}

glm::mat4 transform(const json::object& node)
{
    if (node.contains("matrix"))
    {
        const auto& matrix = array(node, "matrix");
        require(matrix.size() == 16, "A GLB node matrix is invalid.");
        glm::mat4 result;
        for (int i = 0; i < 16; ++i) glm::value_ptr(result)[i] = scalar(matrix[i]);
        require(result[0].w == 0.f && result[1].w == 0.f && result[2].w == 0.f &&
                result[3].w == 1.f, "A GLB node matrix is not affine.");
        return result;
    }
    glm::vec3 position(0.f), scale(1.f);
    glm::quat rotation(1.f, 0.f, 0.f, 0.f);
    if (node.contains("translation"))
    {
        const auto& items = array(node, "translation");
        require(items.size() == 3, "A GLB translation is invalid.");
        position = {scalar(items[0]), scalar(items[1]), scalar(items[2])};
    }
    if (node.contains("scale"))
    {
        const auto& items = array(node, "scale");
        require(items.size() == 3, "A GLB scale is invalid.");
        scale = {scalar(items[0]), scalar(items[1]), scalar(items[2])};
    }
    if (node.contains("rotation"))
    {
        const auto& items = array(node, "rotation");
        require(items.size() == 4, "A GLB rotation is invalid.");
        rotation = {scalar(items[3]), scalar(items[0]), scalar(items[1]), scalar(items[2])};
        require(glm::dot(rotation, rotation) > 0.00001f, "A GLB rotation has zero length.");
        rotation = glm::normalize(rotation);
    }
    return glm::scale(glm::translate(glm::mat4(1.f), position) * glm::mat4_cast(rotation), scale);
}

struct Accessor
{
    const char* data = nullptr;
    std::size_t count = 0, stride = 0, componentSize = 0;
    std::size_t component = 0;
    bool normalized = false;

    std::uint32_t integer(std::size_t row, std::size_t column = 0) const
    {
        const char* start = data + row * stride + column * componentSize;
        if (component == 5121) return read<std::uint8_t>(start);
        if (component == 5123) return read<std::uint16_t>(start);
        return read<std::uint32_t>(start);
    }

    float floating(std::size_t row, std::size_t column) const
    {
        if (component != 5126)
        {
            return static_cast<float>(integer(row, column)) / (component == 5121 ? 255.f : 65535.f);
        }
        const float value = read<float>(data + row * stride + column * componentSize);
        require(std::isfinite(value) && std::abs(value) < 1000000.f, "A GLB vertex or weight has an invalid value.");
        return value;
    }
};

Accessor accessor(const json::object& doc, std::string_view binary, const json::value& id,
                  std::string_view type, std::size_t columns)
{
    const auto& accessors = array(doc, "accessors");
    const auto& views = array(doc, "bufferViews");
    const auto& entry = accessors.at(number(id, accessors.size())).as_object();
    require(!entry.contains("sparse") && field(entry, "type").as_string() == type,
            "This preview needs regular GLB geometry accessors.");
    const auto& view = views.at(number(field(entry, "bufferView"), views.size())).as_object();
    require(number(field(view, "buffer"), 0) == 0, "A GLB accessor refers to an external buffer.");
    const auto start = sizeField(view, "byteOffset", 0, binary.size());
    const auto length = number(field(view, "byteLength"), binary.size() - start);
    const auto offset = sizeField(entry, "byteOffset", 0, length);
    Accessor result;
    result.count = number(field(entry, "count"), maxIndices);
    result.component = number(field(entry, "componentType"), 5126);
    require(result.component == 5121 || result.component == 5123 ||
            result.component == 5125 || result.component == 5126,
            "This GLB accessor uses an unsupported component type.");
    result.componentSize = result.component == 5121 ? 1 : (result.component == 5123 ? 2 : 4);
    const auto element = columns * result.componentSize;
    result.stride = sizeField(view, "byteStride", element, 252);
    require(result.stride >= element && result.count > 0 && element <= length - offset &&
            (result.count - 1) <= (length - offset - element) / result.stride,
            "A GLB accessor extends past its buffer.");
    result.data = binary.data() + start + offset;
    if (const auto* normalized = entry.if_contains("normalized")) result.normalized = normalized->as_bool();
    return result;
}

const glm::mat4 gltfToSL(
    1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f, 0.f, 0.f, -1.f, 0.f, 0.f, 0.f, 0.f, 0.f, 1.f);

std::vector<SkinJoint> skin(const json::object& doc, const json::object& node, std::string_view binary,
                            const Rig& rig)
{
    if (!node.contains("skin")) return {};
    const auto& skins = array(doc, "skins");
    const auto& entry = skins.at(number(field(node, "skin"), skins.size())).as_object();
    const auto& joints = array(entry, "joints");
    const auto& nodes = array(doc, "nodes");
    require(!joints.empty() && joints.size() <= LL_MAX_JOINTS_PER_MESH_OBJECT,
            "This skin exceeds the supported Second Life joint count.");
    Accessor binds;
    if (entry.contains("inverseBindMatrices"))
    {
        binds = accessor(doc, binary, field(entry, "inverseBindMatrices"), "MAT4", 16);
        require(binds.component == 5126 && binds.count == joints.size(), "The GLB inverse binds do not match its joints.");
    }
    std::vector<SkinJoint> result;
    result.reserve(joints.size());
    for (std::size_t i = 0; i < joints.size(); ++i)
    {
        const auto& jointNode = nodes.at(number(joints[i], nodes.size())).as_object();
        const auto name = field(jointNode, "name").as_string();
        SkinJoint joint;
        joint.joint = rig.find(std::string(name));
        require(joint.joint >= 0, "A skin joint is missing from the Second Life skeleton. Check the bone names.");
        if (binds.data)
        {
            for (std::size_t j = 0; j < 16; ++j)
                glm::value_ptr(joint.inverseBind)[j] = binds.floating(i, j);
        }
        // Positions are converted to Z-up when copied into the preview.
        joint.inverseBind = gltfToSL * joint.inverseBind * glm::transpose(gltfToSL);
        result.push_back(joint);
    }
    return result;
}

Surface primitive(const json::object& doc, const json::object& entry, std::string_view binary,
                  const std::vector<SkinJoint>& joints, const glm::mat4& nodeTransform,
                  ImportedModel& model, std::size_t& vertexCount, std::size_t& indexCount,
                  const std::atomic_bool& cancelled)
{
    require(sizeField(entry, "mode", 4, 6) == 4 && array(entry, "targets").empty() && !entry.contains("extensions"),
            "Export triangulated GLB geometry without compression or morph targets.");
    const auto& attributes = field(entry, "attributes").as_object();
    const auto positions = accessor(doc, binary, field(attributes, "POSITION"), "VEC3", 3);
    require(positions.component == 5126 && positions.count <= 65535 &&
            positions.count <= maxVertices - vertexCount, "This GLB exceeds the preview vertex budget.");
    vertexCount += positions.count;

    Accessor normals;
    if (attributes.contains("NORMAL"))
    {
        normals = accessor(doc, binary, field(attributes, "NORMAL"), "VEC3", 3);
        require(normals.component == 5126 && normals.count == positions.count, "The GLB normals are invalid.");
    }
    Accessor jointIds, weights;
    if (!joints.empty())
    {
        require(!attributes.contains("JOINTS_1") && !attributes.contains("WEIGHTS_1"),
                "Use no more than four joint influences per vertex.");
        jointIds = accessor(doc, binary, field(attributes, "JOINTS_0"), "VEC4", 4);
        weights = accessor(doc, binary, field(attributes, "WEIGHTS_0"), "VEC4", 4);
        require((jointIds.component == 5121 || jointIds.component == 5123) &&
                (weights.component == 5126 || (weights.normalized && (weights.component == 5121 || weights.component == 5123))) &&
                jointIds.count == positions.count && weights.count == positions.count,
                "The GLB skin weight data is invalid.");
    }
    const glm::mat4 world = gltfToSL * (joints.empty() ? nodeTransform : glm::mat4(1.f));
    const float determinant = glm::determinant(glm::mat3(world));
    require(std::isfinite(determinant) && std::abs(determinant) > 0.0000001f, "A GLB node has a singular transform.");
    const glm::mat3 normalTransform = glm::transpose(glm::inverse(glm::mat3(world)));
    Surface result;
    result.skin = joints;
    result.vertices.resize(positions.count);
    for (std::size_t i = 0; i < positions.count; ++i)
    {
        if (i % 1024 == 0) require(!cancelled, "Load cancelled.");
        auto& vertex = result.vertices[i];
        vertex.position = glm::vec3(world * glm::vec4(positions.floating(i, 0), positions.floating(i, 1),
                                                     positions.floating(i, 2), 1.f));
        require(std::isfinite(glm::dot(vertex.position, vertex.position)), "A GLB node produces invalid geometry.");
        if (normals.data)
        {
            vertex.normal = normalTransform * glm::vec3(normals.floating(i, 0), normals.floating(i, 1), normals.floating(i, 2));
            require(std::isfinite(glm::dot(vertex.normal, vertex.normal)), "A GLB normal is invalid.");
        }
        if (weights.data)
        {
            float sum = 0.f;
            std::array<float, 4> raw{};
            for (std::size_t w = 0; w < raw.size(); ++w)
            {
                raw[w] = weights.floating(i, w);
                require(raw[w] >= 0.f && jointIds.integer(i, w) < joints.size(), "A vertex has an invalid skin influence.");
                sum += raw[w];
            }
            if (sum <= 0.f)
            {
                ++model.unweighted;
                vertex.weights[0] = 0.9999f;
            }
            else
            {
                if (std::abs(sum - 1.f) > 0.001f) ++model.normalized;
                for (std::size_t w = 0; w < raw.size(); ++w)
                    vertex.weights[w] = static_cast<float>(jointIds.integer(i, w)) + std::min(0.9999f, raw[w] / sum);
            }
        }
    }
    Accessor indices;
    if (entry.contains("indices"))
    {
        indices = accessor(doc, binary, field(entry, "indices"), "SCALAR", 1);
        require(indices.component != 5126, "The GLB triangle index format is invalid.");
    }
    const auto count = indices.data ? indices.count : positions.count;
    require(count % 3 == 0 && count <= maxIndices - indexCount, "This GLB exceeds the preview triangle budget.");
    indexCount += count;
    result.indices.resize(count);
    for (std::size_t i = 0; i < count; i += 3)
    {
        if (i % 3072 == 0) require(!cancelled, "Load cancelled.");
        for (std::size_t j = 0; j < 3; ++j)
        {
            const auto index = indices.data ? indices.integer(i + j) : i + j;
            require(index < positions.count, "A GLB triangle points past the vertex array.");
            result.indices[i + (determinant < 0.f && j > 0 ? 3 - j : j)] = static_cast<std::uint16_t>(index);
        }
        auto& a = result.vertices[result.indices[i]];
        auto& b = result.vertices[result.indices[i + 1]];
        auto& c = result.vertices[result.indices[i + 2]];
        const auto normal = glm::cross(b.position - a.position, c.position - a.position);
        if (glm::dot(normal, normal) < 1e-18f) ++model.degenerate;
        if (!normals.data)
        {
            a.normal += normal;
            b.normal += normal;
            c.normal += normal;
        }
    }
    for (auto& vertex : result.vertices)
    {
        vertex.normal = glm::dot(vertex.normal, vertex.normal) > 1e-18f
                        ? glm::normalize(vertex.normal) : glm::vec3(0.f, 0.f, 1.f);
    }
    model.triangles += count / 3;
    return result;
}

ImportedModel parse(std::string_view bytes, const Rig& rig, const std::atomic_bool& cancelled)
{
    require(bytes.size() >= 28 && bytes.substr(0, 4) == "glTF" && read<std::uint32_t>(bytes.data() + 4) == 2 &&
            read<std::uint32_t>(bytes.data() + 8) == bytes.size(), "Choose a valid binary glTF 2.0 (.glb) model.");
    const auto jsonSize = read<std::uint32_t>(bytes.data() + 12);
    require(jsonSize > 0 && jsonSize <= maxJson && jsonSize % 4 == 0 && jsonSize <= bytes.size() - 28 &&
            bytes.substr(16, 4) == "JSON", "The GLB JSON chunk is invalid or too large.");
    const char* binHeader = bytes.data() + 20 + jsonSize;
    const auto binSize = read<std::uint32_t>(binHeader);
    require(binSize == bytes.size() - 28 - jsonSize && std::string_view(binHeader + 4, 4) == std::string_view("BIN\0", 4),
            "Export a GLB with its geometry embedded.");
    json::parse_options options;
    options.max_depth = 48;
    const auto value = json::parse(bytes.substr(20, jsonSize), json::storage_ptr{}, options);
    const auto& doc = value.as_object();
    const auto& buffers = array(doc, "buffers");
    require(buffers.size() == 1 && !buffers.front().as_object().contains("uri"),
            "Only embedded geometry is supported.");
    const auto byteLength = number(field(buffers.front().as_object(), "byteLength"), binSize);
    const std::string_view binary(binHeader + 8, byteLength);
    require(array(doc, "extensionsRequired").empty(), "This GLB requires an extension unsupported by Rig Preview.");
    const auto& nodes = array(doc, "nodes");
    const auto& meshes = array(doc, "meshes");
    const auto& scenes = array(doc, "scenes");
    require(!nodes.empty() && nodes.size() <= maxNodes && !scenes.empty(), "The GLB scene is missing or too large.");
    const auto& roots = array(scenes.at(sizeField(doc, "scene", 0, scenes.size())).as_object(), "nodes");
    std::vector<bool> visited(nodes.size());
    std::size_t vertices = 0, indices = 0;
    ImportedModel result;
    const auto visit = [&](auto&& self, std::size_t index, const glm::mat4& parent, unsigned depth) -> void
    {
        require(!cancelled, "Load cancelled.");
        require(index < nodes.size() && !visited[index] && depth < 128, "The GLB node hierarchy is invalid or too deep.");
        visited[index] = true;
        const auto& node = nodes[index].as_object();
        const auto matrix = parent * transform(node);
        if (node.contains("mesh"))
        {
            const auto& mesh = meshes.at(number(field(node, "mesh"), meshes.size())).as_object();
            const auto joints = skin(doc, node, binary, rig);
            for (const auto& part : array(mesh, "primitives"))
            {
                require(result.surfaces.size() < maxSurfaces, "This GLB has too many surfaces for Rig Preview.");
                result.surfaces.push_back(primitive(doc, part.as_object(), binary, joints, matrix, result, vertices, indices, cancelled));
            }
        }
        for (const auto& child : array(node, "children")) self(self, number(child, nodes.size()), matrix, depth + 1);
    };
    for (const auto& root : roots) visit(visit, number(root, nodes.size()), glm::mat4(1.f), 0);
    require(!result.surfaces.empty(), "No triangle meshes were found in this GLB scene.");
    bool first = true;
    for (const auto& surface : result.surfaces)
    {
        require(!cancelled, "Load cancelled.");
        for (const auto& vertex : surface.vertices)
        {
            result.boundsMin = first ? vertex.position : glm::min(result.boundsMin, vertex.position);
            result.boundsMax = first ? vertex.position : glm::max(result.boundsMax, vertex.position);
            first = false;
        }
    }
    return result;
}
}

ImportedModel importGlb(const std::string& path, const Rig& standard, const std::atomic_bool& cancelled)
{
    try
    {
        const fsyspath file(path);
        std::string extension = file.extension().string();
        LLStringUtil::toLower(extension);
        require(extension == ".glb", "Choose a self-contained .glb file. Other formats are available in Classic Upload Model.");
        require(file.is_absolute(), "Choose a GLB on this computer.");
#if LL_WINDOWS
        const auto drive = file.root_path().native();
        require(drive.size() == 3 && drive[1] == L':' && GetDriveTypeW(drive.c_str()) != DRIVE_REMOTE,
                "Choose a GLB on this computer.");
#endif
        std::error_code error;
        require(std::filesystem::is_regular_file(file, error) && !error, "Choose a readable local GLB file.");
        llifstream stream(file, std::ios::binary | std::ios::ate);
        const auto size = stream.tellg();
        require(stream.good() && size > 0 && size <= static_cast<std::streamoff>(maxFile), "Choose a GLB file under 48 MB.");
        require(!cancelled, "Load cancelled.");
        std::string bytes(static_cast<std::size_t>(size), '\0');
        stream.seekg(0);
        require(static_cast<bool>(stream.read(bytes.data(), static_cast<std::streamsize>(bytes.size()))), "The GLB could not be read.");
        return parse(bytes, standard, cancelled);
    }
    catch (const ImportError& error)
    {
        ImportedModel result;
        result.error = error.what();
        return result;
    }
    catch (const std::exception&)
    {
        ImportedModel result;
        result.error = "This GLB could not be read. Re-export it from your modeling tool.";
        return result;
    }
}
}
