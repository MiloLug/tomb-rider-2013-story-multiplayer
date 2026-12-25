#pragma once
#include <stddef.h>
#include <stdint.h>
#include <unordered_map>

// How many users each loaded collision mesh has. The game makes such a mesh anew for every user but keeps only the last
// address, and frees that one once per user.
class MeshUsers {
public:
    // The address of a mesh that is loaded, which then has one user more; 0 when it has to be made.
    uint32_t Join(uint32_t mesh) {
        const auto found = meshes_.find(mesh);
        if (found == meshes_.end()) return 0;
        ++found->second.users;
        return found->second.address;
    }
    void Made(uint32_t mesh, uint32_t address) { meshes_[mesh] = {address, 1}; }
    // True when the memory has to go: the last user left, or the mesh was never told.
    bool Leave(uint32_t mesh) {
        const auto found = meshes_.find(mesh);
        if (found == meshes_.end()) return true;
        if (--found->second.users) return false;
        meshes_.erase(found);
        return true;
    }
    size_t size() const { return meshes_.size(); }

private:
    struct Mesh { uint32_t address, users; };
    std::unordered_map<uint32_t, Mesh> meshes_;
};
