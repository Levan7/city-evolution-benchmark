// SPDX-License-Identifier: GPL-2.0-or-later
#ifdef CE_VULKAN
#include <vulkan/vulkan.h>
#include "sdl.hpp"
#include <SDL_vulkan.h>
#include "core.hpp"
#include <fstream>
#include <cstring>
#include <limits>
#include <array>
namespace {
void vk_check(VkResult r,const char* what){if(r!=VK_SUCCESS)throw std::runtime_error(std::string(what)+" failed: "+std::to_string(r));}
#define VK(x) vk_check((x),#x)
constexpr uint64_t timeout_ns=30000000000ull;
struct Buffer{VkBuffer handle{};VkDeviceMemory memory{};};
struct Depth{VkImage image{};VkDeviceMemory memory{};VkImageView view{};};
class Vulkan final:public Renderer{
 VkInstance instance{};VkSurfaceKHR surface{};VkPhysicalDevice physical{};VkDevice device{};VkQueue queue{};uint32_t family=0;VkSwapchainKHR chain{};
 VkRenderPass pass{};VkPipelineLayout layout{};VkPipeline pipeline{};VkCommandPool pool{};VkShaderModule vertex_shader{},fragment_shader{};
 std::vector<VkImage> images;std::vector<VkImageView> views;std::vector<Depth> depths;std::vector<VkFramebuffer> frames;std::vector<VkSemaphore> rendered;std::vector<VkFence> image_fences;
 static constexpr unsigned flight=2;
 std::array<VkCommandBuffer,flight> commands{};std::array<VkSemaphore,flight> acquired{};std::array<VkFence,flight> fences{};unsigned frame=0;Buffer vb,ib;std::vector<Range> draws;
 uint32_t mem_type(uint32_t bits,VkMemoryPropertyFlags flags){VkPhysicalDeviceMemoryProperties p{};vkGetPhysicalDeviceMemoryProperties(physical,&p);for(uint32_t i=0;i<p.memoryTypeCount;i++)if((bits&(1u<<i))&&(p.memoryTypes[i].propertyFlags&flags)==flags)return i;throw std::runtime_error("No suitable Vulkan memory type");}
 void destroy(Buffer& b){if(b.handle)vkDestroyBuffer(device,b.handle,nullptr);if(b.memory)vkFreeMemory(device,b.memory,nullptr);b={};}
 Buffer buffer(VkDeviceSize size,VkBufferUsageFlags usage,VkMemoryPropertyFlags props){
 Buffer b;try{VkBufferCreateInfo c{VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO};c.size=size;c.usage=usage;c.sharingMode=VK_SHARING_MODE_EXCLUSIVE;VK(vkCreateBuffer(device,&c,nullptr,&b.handle));VkMemoryRequirements req{};vkGetBufferMemoryRequirements(device,b.handle,&req);VkMemoryAllocateInfo a{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};a.allocationSize=req.size;a.memoryTypeIndex=mem_type(req.memoryTypeBits,props);VK(vkAllocateMemory(device,&a,nullptr,&b.memory));VK(vkBindBufferMemory(device,b.handle,b.memory,0));return b;}catch(...){destroy(b);throw;}
 }
 VkImageView view(VkImage im,VkFormat format,VkImageAspectFlags aspect){VkImageViewCreateInfo d{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};d.image=im;d.viewType=VK_IMAGE_VIEW_TYPE_2D;d.format=format;d.subresourceRange={aspect,0,1,0,1};VkImageView v{};VK(vkCreateImageView(device,&d,nullptr,&v));return v;}
 void upload(const void* data,VkDeviceSize bytes,VkBufferUsageFlags target,Buffer& output){
 Buffer staging=buffer(bytes,VK_BUFFER_USAGE_TRANSFER_SRC_BIT,VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT|VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);VkCommandBuffer c{};VkFence fence{};
 try{
 void* mapped=nullptr;VK(vkMapMemory(device,staging.memory,0,bytes,0,&mapped));std::memcpy(mapped,data,static_cast<size_t>(bytes));vkUnmapMemory(device,staging.memory);
 output=buffer(bytes,VK_BUFFER_USAGE_TRANSFER_DST_BIT|target,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
 VkCommandBufferAllocateInfo a{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};a.commandPool=pool;a.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;a.commandBufferCount=1;VK(vkAllocateCommandBuffers(device,&a,&c));VkCommandBufferBeginInfo begin{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};begin.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;VK(vkBeginCommandBuffer(c,&begin));VkBufferCopy copy{0,0,bytes};vkCmdCopyBuffer(c,staging.handle,output.handle,1,&copy);
 VkBufferMemoryBarrier b{VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER};b.srcAccessMask=VK_ACCESS_TRANSFER_WRITE_BIT;b.dstAccessMask=target==VK_BUFFER_USAGE_VERTEX_BUFFER_BIT?VK_ACCESS_VERTEX_ATTRIBUTE_READ_BIT:VK_ACCESS_INDEX_READ_BIT;b.srcQueueFamilyIndex=b.dstQueueFamilyIndex=VK_QUEUE_FAMILY_IGNORED;b.buffer=output.handle;b.size=VK_WHOLE_SIZE;vkCmdPipelineBarrier(c,VK_PIPELINE_STAGE_TRANSFER_BIT,VK_PIPELINE_STAGE_VERTEX_INPUT_BIT,0,0,nullptr,1,&b,0,nullptr);VK(vkEndCommandBuffer(c));VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};VK(vkCreateFence(device,&fi,nullptr,&fence));VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};s.commandBufferCount=1;s.pCommandBuffers=&c;VK(vkQueueSubmit(queue,1,&s,fence));VK(vkWaitForFences(device,1,&fence,VK_TRUE,timeout_ns));
 }catch(...){vkDeviceWaitIdle(device);if(fence)vkDestroyFence(device,fence,nullptr);if(c)vkFreeCommandBuffers(device,pool,1,&c);destroy(staging);throw;}
 vkDestroyFence(device,fence,nullptr);vkFreeCommandBuffers(device,pool,1,&c);destroy(staging);
 }
 VkShaderModule shader(const std::filesystem::path& p){std::ifstream file(p,std::ios::binary|std::ios::ate);if(!file)throw std::runtime_error("Missing SPIR-V shader "+p.string());auto n=file.tellg();if(n<=0||n>1048576||static_cast<size_t>(n)%4)throw std::runtime_error("Bad SPIR-V shader");std::vector<uint32_t> code(static_cast<size_t>(n)/4);file.seekg(0);if(!file.read(reinterpret_cast<char*>(code.data()),static_cast<std::streamsize>(n)))throw std::runtime_error("Shader read failed");VkShaderModuleCreateInfo c{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};c.codeSize=code.size()*4;c.pCode=code.data();VkShaderModule m;VK(vkCreateShaderModule(device,&c,nullptr,&m));return m;}
public:
 Vulkan(SDL_Window* window,const Options& o,const World& world):draws(world.draws){
 try{
 unsigned ne=0;if(!SDL_Vulkan_GetInstanceExtensions(window,&ne,nullptr))throw std::runtime_error(SDL_GetError());std::vector<const char*> ext(ne);if(!SDL_Vulkan_GetInstanceExtensions(window,&ne,ext.data()))throw std::runtime_error(SDL_GetError());
 VkApplicationInfo app{VK_STRUCTURE_TYPE_APPLICATION_INFO};app.pApplicationName="City Evolution Benchmark";app.applicationVersion=VK_MAKE_VERSION(0,1,0);app.apiVersion=VK_API_VERSION_1_0;VkInstanceCreateInfo ic{VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO};ic.pApplicationInfo=&app;ic.enabledExtensionCount=ne;ic.ppEnabledExtensionNames=ext.data();VK(vkCreateInstance(&ic,nullptr,&instance));if(!SDL_Vulkan_CreateSurface(window,instance,&surface))throw std::runtime_error(SDL_GetError());
 uint32_t n=0;VK(vkEnumeratePhysicalDevices(instance,&n,nullptr));if(!n)throw std::runtime_error("No Vulkan device");std::vector<VkPhysicalDevice> ps(n);VK(vkEnumeratePhysicalDevices(instance,&n,ps.data()));
 int best=-1;VkPhysicalDeviceProperties props{};
 for(auto p:ps){
  VkPhysicalDeviceProperties pp{};vkGetPhysicalDeviceProperties(p,&pp);if(pp.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU&&!o.smoke)continue;
  uint32_t en=0;VK(vkEnumerateDeviceExtensionProperties(p,nullptr,&en,nullptr));std::vector<VkExtensionProperties> es(en);VK(vkEnumerateDeviceExtensionProperties(p,nullptr,&en,es.data()));if(std::none_of(es.begin(),es.end(),[](auto e){return std::strcmp(e.extensionName,VK_KHR_SWAPCHAIN_EXTENSION_NAME)==0;}))continue;
  uint32_t qn=0;vkGetPhysicalDeviceQueueFamilyProperties(p,&qn,nullptr);std::vector<VkQueueFamilyProperties> qs(qn);vkGetPhysicalDeviceQueueFamilyProperties(p,&qn,qs.data());
  for(uint32_t j=0;j<qn;j++){VkBool32 supported=VK_FALSE;VK(vkGetPhysicalDeviceSurfaceSupportKHR(p,j,surface,&supported));if(!(qs[j].queueFlags&VK_QUEUE_GRAPHICS_BIT)||!supported)continue;
   int score=pp.deviceType==VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU?4:pp.deviceType==VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU?3:pp.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU?0:2;
   if(score>best){best=score;physical=p;family=j;props=pp;}break;
  }
 }
 if(!physical)throw std::runtime_error("No compatible native Vulkan graphics/present queue");
 info.adapter=props.deviceName;info.driver="Vulkan "+std::to_string(VK_VERSION_MAJOR(props.apiVersion))+"."+std::to_string(VK_VERSION_MINOR(props.apiVersion))+"."+std::to_string(VK_VERSION_PATCH(props.apiVersion))+" / driver raw "+std::to_string(props.driverVersion);info.software=props.deviceType==VK_PHYSICAL_DEVICE_TYPE_CPU;
 float priority=1;VkDeviceQueueCreateInfo q{VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO};q.queueFamilyIndex=family;q.queueCount=1;q.pQueuePriorities=&priority;
 const char* extension=VK_KHR_SWAPCHAIN_EXTENSION_NAME;VkDeviceCreateInfo dc{VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO};dc.queueCreateInfoCount=1;dc.pQueueCreateInfos=&q;dc.enabledExtensionCount=1;dc.ppEnabledExtensionNames=&extension;VK(vkCreateDevice(physical,&dc,nullptr,&device));vkGetDeviceQueue(device,family,0,&queue);
 VkSurfaceCapabilitiesKHR caps{};VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(physical,surface,&caps));uint32_t fn=0;VK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&fn,nullptr));std::vector<VkSurfaceFormatKHR> formats(fn);VK(vkGetPhysicalDeviceSurfaceFormatsKHR(physical,surface,&fn,formats.data()));
 VkSurfaceFormatKHR format{};bool found=false;for(auto f:formats)if((f.format==VK_FORMAT_R8G8B8A8_UNORM||f.format==VK_FORMAT_B8G8R8A8_UNORM||f.format==VK_FORMAT_UNDEFINED)&&f.colorSpace==VK_COLOR_SPACE_SRGB_NONLINEAR_KHR){format=f;if(format.format==VK_FORMAT_UNDEFINED)format.format=VK_FORMAT_B8G8R8A8_UNORM;found=true;break;}if(!found)throw std::runtime_error("Vulkan UNORM (non-sRGB shader output) surface format unavailable");
 uint32_t pn=0;VK(vkGetPhysicalDeviceSurfacePresentModesKHR(physical,surface,&pn,nullptr));std::vector<VkPresentModeKHR> modes(pn);VK(vkGetPhysicalDeviceSurfacePresentModesKHR(physical,surface,&pn,modes.data()));auto has=[&](VkPresentModeKHR m){return std::find(modes.begin(),modes.end(),m)!=modes.end();};
 VkPresentModeKHR mode=has(VK_PRESENT_MODE_IMMEDIATE_KHR)?VK_PRESENT_MODE_IMMEDIATE_KHR:has(VK_PRESENT_MODE_MAILBOX_KHR)?VK_PRESENT_MODE_MAILBOX_KHR:VK_PRESENT_MODE_FIFO_KHR;info.uncapped=mode==VK_PRESENT_MODE_IMMEDIATE_KHR;
 VkExtent2D extent=caps.currentExtent;if(extent.width==std::numeric_limits<uint32_t>::max()){extent.width=std::clamp(uint32_t(o.width),caps.minImageExtent.width,caps.maxImageExtent.width);extent.height=std::clamp(uint32_t(o.height),caps.minImageExtent.height,caps.maxImageExtent.height);}
 if(extent.width!=uint32_t(o.width)||extent.height!=uint32_t(o.height))throw std::runtime_error("Vulkan swapchain resolution does not match request");info.width=o.width;info.height=o.height;
 uint32_t count=std::max(caps.minImageCount,2u);if(caps.maxImageCount)count=std::min(count,caps.maxImageCount);
 VkSwapchainCreateInfoKHR sc{VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR};sc.surface=surface;sc.minImageCount=count;sc.imageFormat=format.format;sc.imageColorSpace=format.colorSpace;sc.imageExtent=extent;sc.imageArrayLayers=1;sc.imageUsage=VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;sc.imageSharingMode=VK_SHARING_MODE_EXCLUSIVE;sc.preTransform=caps.currentTransform;sc.compositeAlpha=VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
 if(!(caps.supportedCompositeAlpha&sc.compositeAlpha)){for(auto v:{VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR,VK_COMPOSITE_ALPHA_POST_MULTIPLIED_BIT_KHR,VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR})if(caps.supportedCompositeAlpha&v){sc.compositeAlpha=v;break;}}
 sc.presentMode=mode;sc.clipped=VK_TRUE;VK(vkCreateSwapchainKHR(device,&sc,nullptr,&chain));VK(vkGetSwapchainImagesKHR(device,chain,&count,nullptr));images.resize(count);VK(vkGetSwapchainImagesKHR(device,chain,&count,images.data()));views.resize(count);depths.resize(count);frames.resize(count);rendered.resize(count);image_fences.resize(count);
 VkFormat depth_format=VK_FORMAT_D24_UNORM_S8_UINT;VkFormatProperties fp{};vkGetPhysicalDeviceFormatProperties(physical,depth_format,&fp);if(!(fp.optimalTilingFeatures&VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT))throw std::runtime_error("Vulkan D24S8 depth format unavailable");
 VkAttachmentDescription attachments[2]{};attachments[0].format=format.format;attachments[0].samples=VK_SAMPLE_COUNT_1_BIT;attachments[0].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachments[0].storeOp=VK_ATTACHMENT_STORE_OP_STORE;attachments[0].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachments[0].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;attachments[0].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;attachments[0].finalLayout=VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
 attachments[1].format=depth_format;attachments[1].samples=VK_SAMPLE_COUNT_1_BIT;attachments[1].loadOp=VK_ATTACHMENT_LOAD_OP_CLEAR;attachments[1].storeOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;attachments[1].stencilLoadOp=VK_ATTACHMENT_LOAD_OP_DONT_CARE;attachments[1].stencilStoreOp=VK_ATTACHMENT_STORE_OP_DONT_CARE;attachments[1].initialLayout=VK_IMAGE_LAYOUT_UNDEFINED;attachments[1].finalLayout=VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
 VkAttachmentReference color{0,VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL},depth{1,VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};VkSubpassDescription sub{};sub.pipelineBindPoint=VK_PIPELINE_BIND_POINT_GRAPHICS;sub.colorAttachmentCount=1;sub.pColorAttachments=&color;sub.pDepthStencilAttachment=&depth;
 VkSubpassDependency dep{};dep.srcSubpass=VK_SUBPASS_EXTERNAL;dep.dstSubpass=0;dep.srcStageMask=dep.dstStageMask=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT|VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;dep.dstAccessMask=VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT|VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
 VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO};rp.attachmentCount=2;rp.pAttachments=attachments;rp.subpassCount=1;rp.pSubpasses=&sub;rp.dependencyCount=1;rp.pDependencies=&dep;VK(vkCreateRenderPass(device,&rp,nullptr,&pass));
 VkSemaphoreCreateInfo sem{VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
 for(uint32_t i=0;i<count;i++){
  views[i]=view(images[i],format.format,VK_IMAGE_ASPECT_COLOR_BIT);auto& z=depths[i];VkImageCreateInfo di{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};di.imageType=VK_IMAGE_TYPE_2D;di.format=depth_format;di.extent={extent.width,extent.height,1};di.mipLevels=1;di.arrayLayers=1;di.samples=VK_SAMPLE_COUNT_1_BIT;di.tiling=VK_IMAGE_TILING_OPTIMAL;di.usage=VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;di.sharingMode=VK_SHARING_MODE_EXCLUSIVE;VK(vkCreateImage(device,&di,nullptr,&z.image));VkMemoryRequirements req{};vkGetImageMemoryRequirements(device,z.image,&req);VkMemoryAllocateInfo ma{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};ma.allocationSize=req.size;ma.memoryTypeIndex=mem_type(req.memoryTypeBits,VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);VK(vkAllocateMemory(device,&ma,nullptr,&z.memory));VK(vkBindImageMemory(device,z.image,z.memory,0));z.view=view(z.image,depth_format,VK_IMAGE_ASPECT_DEPTH_BIT|VK_IMAGE_ASPECT_STENCIL_BIT);
  VkImageView v[]={views[i],z.view};VkFramebufferCreateInfo fc{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};fc.renderPass=pass;fc.attachmentCount=2;fc.pAttachments=v;fc.width=extent.width;fc.height=extent.height;fc.layers=1;VK(vkCreateFramebuffer(device,&fc,nullptr,&frames[i]));VK(vkCreateSemaphore(device,&sem,nullptr,&rendered[i]));
 }
 VkPushConstantRange push{VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(Frame)};VkPipelineLayoutCreateInfo lc{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};lc.pushConstantRangeCount=1;lc.pPushConstantRanges=&push;VK(vkCreatePipelineLayout(device,&lc,nullptr,&layout));
 vertex_shader=shader(o.assets/"city.vert.spv");fragment_shader=shader(o.assets/"city.frag.spv");
 VkPipelineShaderStageCreateInfo stages[2]{};stages[0].sType=stages[1].sType=VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;stages[0].stage=VK_SHADER_STAGE_VERTEX_BIT;stages[0].module=vertex_shader;stages[0].pName="main";stages[1].stage=VK_SHADER_STAGE_FRAGMENT_BIT;stages[1].module=fragment_shader;stages[1].pName="main";
 VkVertexInputBindingDescription binding{0,sizeof(Vertex),VK_VERTEX_INPUT_RATE_VERTEX};VkVertexInputAttributeDescription attr[]={{0,0,VK_FORMAT_R32G32B32_SFLOAT,0},{1,0,VK_FORMAT_R32G32B32_SFLOAT,12},{2,0,VK_FORMAT_R32G32B32A32_SFLOAT,24}};
 VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};vi.vertexBindingDescriptionCount=1;vi.pVertexBindingDescriptions=&binding;vi.vertexAttributeDescriptionCount=3;vi.pVertexAttributeDescriptions=attr;
 VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};ia.topology=VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
 VkViewport vp{0,0,float(extent.width),float(extent.height),0,1};VkRect2D rect{{0,0},extent};VkPipelineViewportStateCreateInfo vpstate{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};vpstate.viewportCount=1;vpstate.pViewports=&vp;vpstate.scissorCount=1;vpstate.pScissors=&rect;
 VkPipelineRasterizationStateCreateInfo raster{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};raster.polygonMode=VK_POLYGON_MODE_FILL;raster.cullMode=VK_CULL_MODE_NONE;raster.frontFace=VK_FRONT_FACE_CLOCKWISE;raster.lineWidth=1;
 VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};ms.rasterizationSamples=VK_SAMPLE_COUNT_1_BIT;
 VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};ds.depthTestEnable=VK_TRUE;ds.depthWriteEnable=VK_TRUE;ds.depthCompareOp=VK_COMPARE_OP_LESS;
 VkPipelineColorBlendAttachmentState ca{};ca.colorWriteMask=VK_COLOR_COMPONENT_R_BIT|VK_COLOR_COMPONENT_G_BIT|VK_COLOR_COMPONENT_B_BIT|VK_COLOR_COMPONENT_A_BIT;VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};cb.attachmentCount=1;cb.pAttachments=&ca;
 VkGraphicsPipelineCreateInfo pc{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};pc.stageCount=2;pc.pStages=stages;pc.pVertexInputState=&vi;pc.pInputAssemblyState=&ia;pc.pViewportState=&vpstate;pc.pRasterizationState=&raster;pc.pMultisampleState=&ms;pc.pDepthStencilState=&ds;pc.pColorBlendState=&cb;pc.layout=layout;pc.renderPass=pass;VK(vkCreateGraphicsPipelines(device,VK_NULL_HANDLE,1,&pc,nullptr,&pipeline));
 VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};cp.queueFamilyIndex=family;cp.flags=VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;VK(vkCreateCommandPool(device,&cp,nullptr,&pool));
 upload(world.vertices.data(),world.vertices.size()*sizeof(Vertex),VK_BUFFER_USAGE_VERTEX_BUFFER_BIT,vb);upload(world.indices.data(),world.indices.size()*sizeof(uint32_t),VK_BUFFER_USAGE_INDEX_BUFFER_BIT,ib);
 VkCommandBufferAllocateInfo ac{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};ac.commandPool=pool;ac.level=VK_COMMAND_BUFFER_LEVEL_PRIMARY;ac.commandBufferCount=flight;VK(vkAllocateCommandBuffers(device,&ac,commands.data()));VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};fi.flags=VK_FENCE_CREATE_SIGNALED_BIT;for(unsigned i=0;i<flight;i++){VK(vkCreateSemaphore(device,&sem,nullptr,&acquired[i]));VK(vkCreateFence(device,&fi,nullptr,&fences[i]));}
 }catch(...){cleanup();throw;}
 }
 void render(const Frame& f)override{
 VkFence fence=fences[frame];VK(vkWaitForFences(device,1,&fence,VK_TRUE,timeout_ns));uint32_t index=0;auto result=vkAcquireNextImageKHR(device,chain,timeout_ns,acquired[frame],VK_NULL_HANDLE,&index);if(result!=VK_SUCCESS&&result!=VK_SUBOPTIMAL_KHR)vk_check(result,"Acquire");
 if(image_fences[index])VK(vkWaitForFences(device,1,&image_fences[index],VK_TRUE,timeout_ns));image_fences[index]=fence;VK(vkResetFences(device,1,&fence));VkCommandBuffer c=commands[frame];VK(vkResetCommandBuffer(c,0));VkCommandBufferBeginInfo b{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};b.flags=VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;VK(vkBeginCommandBuffer(c,&b));
 VkClearValue clear[2]{};clear[0].color.float32[0]=f.data[20];clear[0].color.float32[1]=f.data[21];clear[0].color.float32[2]=f.data[22];clear[0].color.float32[3]=1;clear[1].depthStencil={1,0};VkRenderPassBeginInfo r{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};r.renderPass=pass;r.framebuffer=frames[index];r.renderArea={{0,0},{uint32_t(info.width),uint32_t(info.height)}};r.clearValueCount=2;r.pClearValues=clear;vkCmdBeginRenderPass(c,&r,VK_SUBPASS_CONTENTS_INLINE);vkCmdBindPipeline(c,VK_PIPELINE_BIND_POINT_GRAPHICS,pipeline);
 VkDeviceSize off=0;vkCmdBindVertexBuffers(c,0,1,&vb.handle,&off);vkCmdBindIndexBuffer(c,ib.handle,0,VK_INDEX_TYPE_UINT32);vkCmdPushConstants(c,layout,VK_SHADER_STAGE_VERTEX_BIT|VK_SHADER_STAGE_FRAGMENT_BIT,0,sizeof(Frame),f.data.data());for(auto d:draws)vkCmdDrawIndexed(c,d.count,1,d.first,0,0);vkCmdEndRenderPass(c);VK(vkEndCommandBuffer(c));
 VkPipelineStageFlags wait=VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;VkSubmitInfo s{VK_STRUCTURE_TYPE_SUBMIT_INFO};s.waitSemaphoreCount=1;s.pWaitSemaphores=&acquired[frame];s.pWaitDstStageMask=&wait;s.commandBufferCount=1;s.pCommandBuffers=&c;s.signalSemaphoreCount=1;s.pSignalSemaphores=&rendered[index];VK(vkQueueSubmit(queue,1,&s,fence));
 VkPresentInfoKHR p{VK_STRUCTURE_TYPE_PRESENT_INFO_KHR};p.waitSemaphoreCount=1;p.pWaitSemaphores=&rendered[index];p.swapchainCount=1;p.pSwapchains=&chain;p.pImageIndices=&index;result=vkQueuePresentKHR(queue,&p);if(result!=VK_SUCCESS&&result!=VK_SUBOPTIMAL_KHR)vk_check(result,"Present");frame=(frame+1)%flight;
 }
 void finish()override{VK(vkDeviceWaitIdle(device));}
 void cleanup(){if(device){vkDeviceWaitIdle(device);for(auto f:fences)if(f)vkDestroyFence(device,f,nullptr);for(auto s:acquired)if(s)vkDestroySemaphore(device,s,nullptr);for(auto s:rendered)if(s)vkDestroySemaphore(device,s,nullptr);if(pool)vkDestroyCommandPool(device,pool,nullptr);destroy(vb);destroy(ib);if(pipeline)vkDestroyPipeline(device,pipeline,nullptr);if(vertex_shader)vkDestroyShaderModule(device,vertex_shader,nullptr);if(fragment_shader)vkDestroyShaderModule(device,fragment_shader,nullptr);if(layout)vkDestroyPipelineLayout(device,layout,nullptr);for(auto f:frames)if(f)vkDestroyFramebuffer(device,f,nullptr);for(auto z:depths){if(z.view)vkDestroyImageView(device,z.view,nullptr);if(z.image)vkDestroyImage(device,z.image,nullptr);if(z.memory)vkFreeMemory(device,z.memory,nullptr);}for(auto v:views)if(v)vkDestroyImageView(device,v,nullptr);if(pass)vkDestroyRenderPass(device,pass,nullptr);if(chain)vkDestroySwapchainKHR(device,chain,nullptr);vkDestroyDevice(device,nullptr);}if(surface)vkDestroySurfaceKHR(instance,surface,nullptr);if(instance)vkDestroyInstance(instance,nullptr);}
 ~Vulkan()override{cleanup();}
};
}
std::unique_ptr<Renderer> make_vk(void* window,const Options& o,const World& world){return std::make_unique<Vulkan>(static_cast<SDL_Window*>(window),o,world);}
#endif
