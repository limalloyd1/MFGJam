#pragma once
// Model.h - Assimp model loader for the OpenGL (glad) + SDL2 project.
//
// Vertex layout (matches charVert in window.cpp):
//   location 0 = position (vec3), 1 = normal (vec3), 2 = texcoord (vec2)
//
// Usage:
//   Model* m = new Model("3DModels/Daywalker/Daywalker.obj");   // loads in ctor - do NOT call loadModel again
//   m->Draw(shaderProgram);                                      // binds the program itself
//
// Textures need stb_image.h. If it is on your include path it is picked up
// automatically. The stb implementation is NOT defined here (your
// stb_image.cpp provides it); define MODEL_DEFINE_STB_IMPLEMENTATION before
// including this header only if nothing else does.

#include <string>
#include <vector>
#include <map>
#include <cstdio>
#include <cfloat>
#include <algorithm>

#include "gl.h"
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include <assimp/Importer.hpp>
#include <assimp/scene.h>
#include <assimp/postprocess.h>

#if __has_include("stb_image.h")
	// The implementation lives in your stb_image.cpp. Only define
	// MODEL_DEFINE_STB_IMPLEMENTATION if nothing else in the project does.
	#ifdef MODEL_DEFINE_STB_IMPLEMENTATION
		#define STB_IMAGE_IMPLEMENTATION
	#endif
	#include "stb_image.h"
	#define MODEL_HAS_STB 1
#else
	#pragma message("Model.h: stb_image.h not found - textures disabled, meshes use the 'color' uniform")
#endif

struct Vertex {
	glm::vec3 Position;
	glm::vec3 Normal;
	glm::vec2 TexCoords;
};

class Mesh {
public:
	std::vector<Vertex> vertices;
	std::vector<unsigned int> indices;
	GLuint diffuseTex = 0; // 0 = no texture

	Mesh(std::vector<Vertex> v, std::vector<unsigned int> i, GLuint tex)
		: vertices(std::move(v)), indices(std::move(i)), diffuseTex(tex) { setup(); }

	Mesh(const Mesh&) = delete;
	Mesh& operator=(const Mesh&) = delete;
	Mesh(Mesh&& o) noexcept
		: vertices(std::move(o.vertices)), indices(std::move(o.indices)),
		  diffuseTex(o.diffuseTex), VAO(o.VAO), VBO(o.VBO), EBO(o.EBO) {
		o.VAO = o.VBO = o.EBO = 0;
	}
	~Mesh() {
		if (VAO) glDeleteVertexArrays(1, &VAO);
		if (VBO) glDeleteBuffers(1, &VBO);
		if (EBO) glDeleteBuffers(1, &EBO);
	}

	// Shader must already be in use (Model::Draw does that).
	void Draw(GLuint shader) const {
		if (diffuseTex) {
			glActiveTexture(GL_TEXTURE0);
			glBindTexture(GL_TEXTURE_2D, diffuseTex);
			glUniform1i(glGetUniformLocation(shader, "texture_diffuse1"), 0);
		}
		glUniform1i(glGetUniformLocation(shader, "hasTexture"), diffuseTex ? 1 : 0);

		glBindVertexArray(VAO);
		glDrawElements(GL_TRIANGLES, (GLsizei)indices.size(), GL_UNSIGNED_INT, 0);
		glBindVertexArray(0);
	}

private:
	GLuint VAO = 0, VBO = 0, EBO = 0;

	void setup() {
		glGenVertexArrays(1, &VAO);
		glGenBuffers(1, &VBO);
		glGenBuffers(1, &EBO);

		glBindVertexArray(VAO);
		glBindBuffer(GL_ARRAY_BUFFER, VBO);
		glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(Vertex), vertices.data(), GL_STATIC_DRAW);
		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, indices.size() * sizeof(unsigned int), indices.data(), GL_STATIC_DRAW);

		glEnableVertexAttribArray(0);
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Position));
		glEnableVertexAttribArray(1);
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, Normal));
		glEnableVertexAttribArray(2);
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), (void*)offsetof(Vertex, TexCoords));

		glBindVertexArray(0);
	}
};

class Model {
public:
	glm::vec3 boundsMin = glm::vec3(FLT_MAX);
	glm::vec3 boundsMax = glm::vec3(-FLT_MAX);

	explicit Model(const std::string& path) { loadModel(path); }
	~Model() { clear(); }
	Model(const Model&) = delete;
	Model& operator=(const Model&) = delete;

	// Safe to call more than once: previous data is released first.
	void loadModel(const std::string& path) {
		clear();

		Assimp::Importer importer;
		const aiScene* scene = importer.ReadFile(path,
			aiProcess_Triangulate |
			aiProcess_GenSmoothNormals |
			aiProcess_JoinIdenticalVertices |
			aiProcess_SortByPType |
			aiProcess_FlipUVs);

		if (!scene || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) || !scene->mRootNode) {
			printf("Model: failed to load '%s': %s\n", path.c_str(), importer.GetErrorString());
			printf("Model: (working directory matters - paths are relative to where you launch the exe)\n");
			return;
		}

		size_t slash = path.find_last_of("/\\");
		directory = (slash == std::string::npos) ? "." : path.substr(0, slash);

		processNode(scene->mRootNode, scene, glm::mat4(1.0f));

		size_t verts = 0;
		for (auto& m : meshes) verts += m.vertices.size();
		printf("Model: '%s' -> %zu meshes, %zu vertices, %zu textures\n",
			path.c_str(), meshes.size(), verts, textureCache.size());
		printf("Model: bounds min(%.3f, %.3f, %.3f) max(%.3f, %.3f, %.3f)\n",
			boundsMin.x, boundsMin.y, boundsMin.z, boundsMax.x, boundsMax.y, boundsMax.z);
	}

	bool loaded() const { return !meshes.empty(); }

	void Draw(GLuint shader) const {
		glUseProgram(shader);
		for (const Mesh& m : meshes) m.Draw(shader);
	}

	// Lowest point of the model (use to put its feet on the ground).
	float minY() const { return loaded() ? boundsMin.y : 0.0f; }

	// Uniform scale that makes the model targetHeight units tall.
	float scaleForHeight(float targetHeight) const {
		float h = boundsMax.y - boundsMin.y;
		return (loaded() && h > 1e-6f) ? targetHeight / h : 1.0f;
	}

private:
	std::vector<Mesh> meshes;
	std::map<std::string, GLuint> textureCache;
	std::string directory;

	void clear() {
		meshes.clear();
		for (auto& kv : textureCache) if (kv.second) glDeleteTextures(1, &kv.second);
		textureCache.clear();
		boundsMin = glm::vec3(FLT_MAX);
		boundsMax = glm::vec3(-FLT_MAX);
	}

	static glm::mat4 toGlm(const aiMatrix4x4& m) {
		// Assimp is row-major, glm is column-major
		return glm::transpose(glm::make_mat4(&m.a1));
	}

	void processNode(aiNode* node, const aiScene* scene, const glm::mat4& parent) {
		glm::mat4 xf = parent * toGlm(node->mTransformation);
		for (unsigned i = 0; i < node->mNumMeshes; i++)
			processMesh(scene->mMeshes[node->mMeshes[i]], scene, xf);
		for (unsigned i = 0; i < node->mNumChildren; i++)
			processNode(node->mChildren[i], scene, xf);
	}

	void processMesh(aiMesh* mesh, const aiScene* scene, const glm::mat4& xf) {
		std::vector<Vertex> vertices;
		std::vector<unsigned int> indices;
		glm::mat3 normalMat = glm::mat3(glm::transpose(glm::inverse(xf)));

		vertices.reserve(mesh->mNumVertices);
		for (unsigned i = 0; i < mesh->mNumVertices; i++) {
			Vertex v;
			glm::vec3 p(mesh->mVertices[i].x, mesh->mVertices[i].y, mesh->mVertices[i].z);
			v.Position = glm::vec3(xf * glm::vec4(p, 1.0f));

			if (mesh->HasNormals()) {
				glm::vec3 n(mesh->mNormals[i].x, mesh->mNormals[i].y, mesh->mNormals[i].z);
				v.Normal = glm::normalize(normalMat * n);
			} else {
				v.Normal = glm::vec3(0.0f, 1.0f, 0.0f);
			}

			if (mesh->mTextureCoords[0])
				v.TexCoords = glm::vec2(mesh->mTextureCoords[0][i].x, mesh->mTextureCoords[0][i].y);
			else
				v.TexCoords = glm::vec2(0.0f);

			boundsMin = glm::min(boundsMin, v.Position);
			boundsMax = glm::max(boundsMax, v.Position);
			vertices.push_back(v);
		}

		for (unsigned i = 0; i < mesh->mNumFaces; i++) {
			const aiFace& f = mesh->mFaces[i];
			if (f.mNumIndices != 3) continue; // skip stray lines/points
			for (unsigned j = 0; j < 3; j++) indices.push_back(f.mIndices[j]);
		}

		GLuint tex = 0;
		if (mesh->mMaterialIndex < scene->mNumMaterials) {
			aiMaterial* mat = scene->mMaterials[mesh->mMaterialIndex];
			if (mat->GetTextureCount(aiTextureType_DIFFUSE) > 0) {
				aiString str;
				mat->GetTexture(aiTextureType_DIFFUSE, 0, &str);
				tex = loadTexture(str.C_Str(), scene);
			}
		}
		if (!tex)
			printf("Model: mesh '%s' has no usable diffuse texture - it will use the 'color' uniform\n",
				mesh->mName.C_Str());

		meshes.emplace_back(std::move(vertices), std::move(indices), tex);
	}

#ifdef MODEL_HAS_STB
	static GLuint uploadTexture(unsigned char* data, int w, int h) {
		GLuint id;
		glGenTextures(1, &id);
		glBindTexture(GL_TEXTURE_2D, id);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
		glGenerateMipmap(GL_TEXTURE_2D);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		return id;
	}

	GLuint loadTexture(std::string file, const aiScene* scene) {
		const std::string key = file; // cache under the name as the material wrote it
		auto cached = textureCache.find(key);
		if (cached != textureCache.end()) return cached->second;

		GLuint id = 0;

		// Embedded texture (glb/fbx etc., names look like "*0")
		if (const aiTexture* emb = scene->GetEmbeddedTexture(file.c_str())) {
			int w, h, n;
			unsigned char* data = nullptr;
			if (emb->mHeight == 0) // compressed (png/jpg bytes)
				data = stbi_load_from_memory((const unsigned char*)emb->pcData, (int)emb->mWidth, &w, &h, &n, 4);
			if (data) { id = uploadTexture(data, w, h); stbi_image_free(data); }
			else printf("Model: could not decode embedded texture '%s'\n", file.c_str());
			textureCache[key] = id;
			return id;
		}

		// MTL files authored on Windows often contain backslashes
		std::replace(file.begin(), file.end(), '\\', '/');
		std::string base = file.substr(file.find_last_of('/') == std::string::npos ? 0 : file.find_last_of('/') + 1);

		// Try as written, then just the filename next to the model
		std::string candidates[] = { directory + "/" + file, directory + "/" + base, file };
		stbi_set_flip_vertically_on_load(false); // UVs are flipped by aiProcess_FlipUVs instead
		for (const std::string& c : candidates) {
			int w, h, n;
			unsigned char* data = stbi_load(c.c_str(), &w, &h, &n, 4);
			if (!data) continue;
			id = uploadTexture(data, w, h);
			stbi_image_free(data);
			printf("Model: loaded texture '%s' (%dx%d)\n", c.c_str(), w, h);
			break;
		}
		if (!id) printf("Model: texture not found: '%s' (looked in '%s')\n", file.c_str(), directory.c_str());

		textureCache[key] = id;
		return id;
	}
#else
	GLuint loadTexture(std::string, const aiScene*) { return 0; }
#endif
};
