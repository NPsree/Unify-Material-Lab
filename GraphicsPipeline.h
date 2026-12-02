#pragma once

class GraphicsPipeline {
public:
    GraphicsPipeline(Device* device, SwapChain* swapchain, VkDescriptorSetLayout descriptorSetLayout);

    VkPipeline getGraphicsPipeline() const { return graphicsPipeline; }
    VkPipelineLayout getPipelineLayout() const { return pipelineLayout; }
    void DeletePipeline(Device* device);

private:
    VkPipeline graphicsPipeline;
    VkPipelineLayout pipelineLayout;

    std::vector<char> readFile(const std::string& filename);
    VkShaderModule createShaderModule(const std::vector<char>& code, Device* device);
};