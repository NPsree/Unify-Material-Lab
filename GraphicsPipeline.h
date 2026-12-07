#pragma once

class GraphicsPipeline {
public:
    GraphicsPipeline(Device* device, VkRenderPass renderPass, VkDescriptorSetLayout descriptorSetLayout, const char* vertexPath, const char* fragmentPath, bool blending = true);

    VkPipeline getGraphicsPipeline() const { return graphicsPipeline; }
    VkPipelineLayout getPipelineLayout() const { return pipelineLayout; }
    void DeletePipeline(Device* device);

private:
    VkPipeline graphicsPipeline;
    VkPipelineLayout pipelineLayout;

    std::vector<char> readFile(const std::string& filename);
    VkShaderModule createShaderModule(const std::vector<char>& code, Device* device);
};