cmake --build build -j$(nproc)
UNIFY_VALIDATION=0 VK_DRIVER_FILES=/usr/share/vulkan/icd.d/nvidia_icd.json ./build/unify-material-lab