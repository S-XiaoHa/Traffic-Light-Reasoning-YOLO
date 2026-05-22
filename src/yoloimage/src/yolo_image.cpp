#include <fstream>
#include <filesystem>
#include "NvOnnxParser.h"
#include "yolo_image.h"

namespace fs = std::filesystem;
/******************************************public fusion*********************/
static float computeIoU(const cv::Rect& a, const cv::Rect& b) {
    int interLeft = std::max(a.x, b.x);
    int interTop = std::max(a.y, b.y);
    int interRight = std::min(a.x + a.width, b.x + b.width);
    int interBottom = std::min(a.y + a.height, b.y + b.height);
    if (interRight <= interLeft || interBottom <= interTop)
        return 0.0f;
    int interArea = (interRight - interLeft) * (interBottom - interTop);
    int areaA = a.width * a.height;
    int areaB = b.width * b.height;
    return static_cast<float>(interArea) / (areaA + areaB - interArea);
}

static std::vector<YOLOInferResult> nms(const std::vector<YOLOInferResult>& inputs,
                                        float iouThreshold) {
    if (inputs.empty()) return {};
    std::vector<YOLOInferResult> sorted = inputs;
    std::sort(sorted.begin(), sorted.end(),
              [](const YOLOInferResult& a, const YOLOInferResult& b) {
                  return a.score > b.score;
              });
    std::vector<YOLOInferResult> kept;
    std::vector<bool> suppressed(sorted.size(), false);
    for (size_t i = 0; i < sorted.size(); ++i) {
        if (suppressed[i]) continue;
        kept.push_back(sorted[i]);

        for (size_t j = i + 1; j < sorted.size(); ++j) {
            if (suppressed[j]) continue;
            float iou = computeIoU(sorted[i].rect, sorted[j].rect);
            if (iou > iouThreshold) {
                suppressed[j] = true;
            }
        }
    }
    return kept;
}

cv::Mat sigmoid(const cv::Mat& inputMat) {
    cv::Mat outputMat;
    cv::exp(-inputMat, outputMat);
    cv::divide(1, 1 + outputMat, outputMat);
    return outputMat;
}
/*************************************************类函数******************************/
Yolo26Seg::Yolo26Seg(const Config& config) {
    modelFile_ = config.modelFile;
    scoreThreshold_ = config.scoreThreshold;
    logger_ = new Logger();
}

Yolo26Seg::~Yolo26Seg() {
    if (context_) delete context_;
    if (engine_) delete engine_;
    delete logger_;
}

bool Yolo26Seg::init() {
    if (!fs::exists(modelFile_)) {
        std::cout << "Model file not found: " << modelFile_ << std::endl;
        return false;
    }
    std::cout << "Loading model: " << modelFile_ << std::endl;
    return initFromOnnx(modelFile_);
}

bool Yolo26Seg::initFromOnnx(const std::string& onnxPath) {
    std::string enginePath = fs::path(onnxPath).replace_extension(".engine").string();
    if (fs::exists(enginePath)) {
        std::cout << "Loading cached engine: " << enginePath << std::endl;
        std::ifstream engineFile(enginePath, std::ios::binary);
        if (!engineFile.is_open()) {
            std::cout << "Failed to open engine file." << std::endl;
            return false;
        }
        engineFile.seekg(0, std::ios::end);
        size_t engineSize = engineFile.tellg();
        engineFile.seekg(0, std::ios::beg);
        std::vector<char> engineData(engineSize);
        engineFile.read(engineData.data(), engineSize);
        engineFile.close();

        nvinfer1::IRuntime* runtime = nvinfer1::createInferRuntime(*logger_);
        if (!runtime) {
            std::cout << "Failed to create runtime." << std::endl;
            return false;
        }
        engine_ = runtime->deserializeCudaEngine(engineData.data(), engineSize);
        if (!engine_) {
            std::cout << "Failed to deserialize engine." << std::endl;
            delete runtime;
            return false;
        }
        context_ = engine_->createExecutionContext();
        if (!context_) {
            std::cout << "Failed to create context from deserialized engine." << std::endl;
            delete runtime;
            return false;
        }
        delete runtime;

        retrieveNetInfo();       
        if (inputsNum_ == 0 || outputsNum_ == 0) {
            std::cout << "Engine has no inputs or outputs." << std::endl;
            return false;
        }
        modelHeight_ = vecInputDims_[0].d[2]; 
        modelWidth_ = vecInputDims_[0].d[3];
        std::cout << "Engine loaded. Model size: " << modelWidth_ << "x" << modelHeight_ << std::endl;
        return true;
    }
    std::cout << "No cached engine, building from ONNX: " << onnxPath << std::endl;
    std::ifstream onnxFile(onnxPath, std::ios::binary);
    if (!onnxFile.is_open()) {
        std::cout << "Failed to open ONNX file." << std::endl;
        return false;
    }
    onnxFile.seekg(0, std::ios::end);
    size_t onnxSize = onnxFile.tellg();
    onnxFile.seekg(0, std::ios::beg);
    std::vector<char> onnxData(onnxSize);
    onnxFile.read(onnxData.data(), onnxSize);
    onnxFile.close();

    nvinfer1::IBuilder* builder = nvinfer1::createInferBuilder(*logger_);
    const auto explicitBatch = 1U << static_cast<uint32_t>(nvinfer1::NetworkDefinitionCreationFlag::kEXPLICIT_BATCH);
    nvinfer1::INetworkDefinition* network = builder->createNetworkV2(explicitBatch);
    nvinfer1::IBuilderConfig* config = builder->createBuilderConfig();
    if (builder->platformHasFastFp16()) {
        config->setFlag(nvinfer1::BuilderFlag::kFP16);
        std::cout << "FP16 enabled for engine building." << std::endl;
    }
    else {
        std::cout << "Device does not support FP16, using FP32." << std::endl;
    }
    config->setMemoryPoolLimit(nvinfer1::MemoryPoolType::kWORKSPACE, 1ULL << 30); // 1GB
    nvonnxparser::IParser* parser = nvonnxparser::createParser(*network, *logger_);
    if (!parser->parse(onnxData.data(), onnxSize)) {
        std::cout << "Failed to parse ONNX." << std::endl;
        return false;
    }

    std::cout << "Building TensorRT engine (may take a while)..." << std::endl;
    engine_ = builder->buildEngineWithConfig(*network, *config);
    if (!engine_) {
        std::cout << "Build engine failed." << std::endl;
        return false;
    }
    context_ = engine_->createExecutionContext();
    if (!context_) {
        std::cout << "Create context failed." << std::endl;
        return false;
    }
    nvinfer1::IHostMemory* serializedModel = engine_->serialize();
    if (serializedModel) {
        std::ofstream engineFile(enginePath, std::ios::binary); 
        if (engineFile.is_open()) {
            engineFile.write(static_cast<char*>(serializedModel->data()), serializedModel->size());
            engineFile.close();
            std::cout << "Engine cached to: " << enginePath << std::endl;
        }
        delete serializedModel;
    }
    //新增10自适应版本捕获张量API
    /*{
    	input_idx = engine.get_binding_index('input')
    	output_idx = engine.get_binding_index('output')
    	context.set_binding_shape(input_idx, input_shape)
    	context.set_tensor_address(input_idx, input_ptr)
    	context.execute_async_v2(bindings, stream_handle)
    }*/
    retrieveNetInfo(); //然后导入t10接口函数
    delete parser;
    delete network;
    delete config;
    delete builder;
    if (inputsNum_ == 0 || outputsNum_ == 0) {
        std::cout << "Network has no inputs or outputs." << std::endl;
        return false;
    }
    modelHeight_ = vecInputDims_[0].d[2];
    modelWidth_ = vecInputDims_[0].d[3];
    return true;
}

void Yolo26Seg::retrieveNetInfo() {
    int ioCount = engine_->getNbIOTensors();
    std::cout << "number of I/O tensors: " << ioCount << std::endl;

    vecInputDims_.clear();
    vecInputLayerNames_.clear();
    inputSizes_.clear();
    vecOutputDims_.clear();
    vecOutputLayerNames_.clear();
    outputSizes_.clear();

    int inputCnt = 0, outputCnt = 0;
    for (int i = 0; i < ioCount; ++i) {
        const char* name = engine_->getIOTensorName(i); //需要从tensorrt8->迁移到tensorrt10
        nvinfer1::TensorIOMode mode = engine_->getTensorIOMode(name);
        nvinfer1::Dims dims = engine_->getTensorShape(name);

        if (mode == nvinfer1::TensorIOMode::kINPUT) {
            vecInputDims_.push_back(dims);
            vecInputLayerNames_.emplace_back(name);
            std::cout << "Input tensor: " << name << std::endl;
            size_t size = sizeof(float);
            for (int d = 0; d < dims.nbDims; ++d) {
                std::cout << "  dim" << d << ": " << dims.d[d] << std::endl;
                size *= dims.d[d];
            }
            inputSizes_.push_back(size);
            inputCnt++;
        }
        else if (mode == nvinfer1::TensorIOMode::kOUTPUT) {
            vecOutputDims_.push_back(dims);
            vecOutputLayerNames_.emplace_back(name);
            std::cout << "Output tensor: " << name << std::endl;
            size_t size = sizeof(float);
            for (int d = 0; d < dims.nbDims; ++d) {
                std::cout << "  dim" << d << ": " << dims.d[d] << std::endl;
                size *= dims.d[d];
            }
            outputSizes_.push_back(size);
            outputCnt++;
        }
    }
    inputsNum_ = inputCnt;
    outputsNum_ = outputCnt;
    std::cout << "Total inputs: " << inputsNum_ << ", outputs: " << outputsNum_ << std::endl;
}

std::vector<YOLOInferResult> Yolo26Seg::inference(const cv::Mat& image) {
    imageWidth_ = image.cols;
    imageHeight_ = image.rows;

    cv::Mat blob = cv::dnn::blobFromImage(image, 1.0 / 255.0,
                                          cv::Size(modelWidth_, modelHeight_),
                                          cv::Scalar(), true, false, CV_32F);

    cudaSetDevice(deviceId_);
    cudaStream_t stream;
    cudaStreamCreate(&stream);

    // 分配主机锁页内存
    std::vector<void*> outputHostBuffers(outputsNum_);
    for (size_t i = 0; i < outputsNum_; ++i) {
        cudaHostAlloc(&outputHostBuffers[i], outputSizes_[i], 0);
    }
    // 设备内存
    std::vector<void*> inputDeviceBuffers(inputsNum_);
    std::vector<void*> outputDeviceBuffers(outputsNum_);
    for (size_t i = 0; i < inputsNum_; ++i) {
        cudaMalloc(&inputDeviceBuffers[i], inputSizes_[i]);
    }
    for (size_t i = 0; i < outputsNum_; ++i) {
        cudaMalloc(&outputDeviceBuffers[i], outputSizes_[i]);
    }

    // 拷贝输入数据到设备
    cudaMemcpyAsync(inputDeviceBuffers[0], blob.data, inputSizes_[0], cudaMemcpyHostToDevice, stream);

    // 绑定地址
    for (size_t i = 0; i < inputsNum_; ++i) {
        context_->setInputTensorAddress(vecInputLayerNames_[i].c_str(), inputDeviceBuffers[i]);
    }
    for (size_t i = 0; i < outputsNum_; ++i) {
        context_->setOutputTensorAddress(vecOutputLayerNames_[i].c_str(), outputDeviceBuffers[i]);
    }

#if NV_TENSORRT_MAJOR >= 10
    context_->enqueueV3(stream);
#else
    context_->enqueueV2(deviceBuffers, stream, nullptr);
#endif

    // 拷贝输出回主机
    for (size_t i = 0; i < outputsNum_; ++i) {
        cudaMemcpyAsync(outputHostBuffers[i], outputDeviceBuffers[i], outputSizes_[i], cudaMemcpyDeviceToHost, stream);
    }
    cudaStreamSynchronize(stream);
    cudaStreamDestroy(stream);

    // 封装输出
    std::vector<InferenceOutput> inferOutputs(outputsNum_);
    for (size_t i = 0; i < outputsNum_; ++i) {
        inferOutputs[i].data = std::shared_ptr<float>(static_cast<float*>(outputHostBuffers[i]),
                                                      [](float* p) { cudaFreeHost(p); });
        inferOutputs[i].size = outputSizes_[i];
    }

    // 释放设备内存
    for (auto ptr : inputDeviceBuffers) cudaFree(ptr);
    for (auto ptr : outputDeviceBuffers) cudaFree(ptr);

    return postProcessing(inferOutputs);
}

std::vector<YOLOInferResult> Yolo26Seg::postProcessing(std::vector<InferenceOutput>& inferOutputs) const {
    // 根据输出维度自动选择模式
    if (outputsNum_ == 1 && vecOutputDims_[0].nbDims == 3 && vecOutputDims_[0].d[2] == 6) {
        return postProcessingDetection(inferOutputs);
    }
    else if (outputsNum_ == 2 && vecOutputDims_[0].d[2] == 38) {
        return postProcessingSegmentation(inferOutputs);
    }
    else {
        std::cout << "Unsupported output format: outputsNum=" << outputsNum_
            << ", dims=" << (outputsNum_ > 0 ? vecOutputDims_[0].d[2] : 0) << std::endl;
        return {};
    }
}

std::vector<YOLOInferResult> Yolo26Seg::postProcessingDetection(std::vector<InferenceOutput>& inferOutputs) const {
    if (outputsNum_ != 1 || inferOutputs.size() != 1) {
        std::cout << "Detection model should have exactly 1 output" << std::endl;
        return {};
    }
    size_t numDetections = vecOutputDims_[0].d[1];
    size_t dims = vecOutputDims_[0].d[2];
    float* detBuff = static_cast<float*>(inferOutputs[0].data.get());
    cv::Mat outputMat((int)numDetections, (int)dims, CV_32F, detBuff);
    std::vector<YOLOInferResult> results;
    for (int i = 0; i < (int)numDetections; ++i) {
        const float* data = outputMat.ptr<float>(i);
        float x1 = data[0], y1 = data[1], x2 = data[2], y2 = data[3];
        float score = data[4];
        int classId = (int)data[5];
        if (score < scoreThreshold_) continue;
        int left = int(x1 * imageWidth_ / modelWidth_);
        int top = int(y1 * imageHeight_ / modelHeight_);
        int right = int(x2 * imageWidth_ / modelWidth_);
        int bottom = int(y2 * imageHeight_ / modelHeight_);
        cv::Rect rect(left, top, right - left, bottom - top);
        rect &= cv::Rect(0, 0, imageWidth_, imageHeight_);
        YOLOInferResult res;
        res.rect = rect;
        res.mask = cv::Mat();
        res.score = score;
        res.classIndex = classId;
        res.index = i;
        results.push_back(res);
    }
    float nmsIouThreshold = 0.25f;
    return nms(results, nmsIouThreshold);
}

// 分割后处理逻辑函数
std::vector<YOLOInferResult> Yolo26Seg::postProcessingSegmentation(std::vector<InferenceOutput>& inferOutputs) const {
    if (outputsNum_ != 2 || inferOutputs.size() != 2) {
        std::cout << "Yolo10/26 segmentation model can only have two outputs" << std::endl;
        return {};
    }
    // 确定检测头和原型头的索引，非常规检测模型，
    int detIndex = 0, protoIndex = 1;
    if (vecOutputDims_[0].d[2] != 38) {
        // 如果第一个输出不是38维，则交换
        detIndex = 1;
        protoIndex = 0;
    }

    size_t numDetection = vecOutputDims_[detIndex].d[1]; // 300
    size_t dimension = vecOutputDims_[detIndex].d[2]; // 应为38
    size_t numProtos = vecOutputDims_[protoIndex].d[1]; // 32
    size_t protoH = vecOutputDims_[protoIndex].d[2]; // 32
    size_t protoW = vecOutputDims_[protoIndex].d[3]; // 32

    float scaleX = static_cast<float>(protoW) / static_cast<float>(vecInputDims_[0].d[3]);
    float scaleY = static_cast<float>(protoH) / static_cast<float>(vecInputDims_[0].d[2]);

    if (dimension < 38 || numProtos != 32) {
        return {};
    }

    auto* detBuff = static_cast<float*>(inferOutputs[detIndex].data.get());
    auto* protoBuff = static_cast<float*>(inferOutputs[protoIndex].data.get());

    cv::Mat output0Mat(static_cast<int>(numDetection), static_cast<int>(dimension), CV_32F, detBuff);
    cv::Mat output1Mat(static_cast<int>(numProtos), static_cast<int>(protoH * protoW), CV_32F, protoBuff);

    std::vector<YOLOInferResult> inferResults;

    for (int i = 0; i < numDetection; i++) {
        auto* data = output0Mat.ptr<float>(i);

        float x1 = data[0], y1 = data[1], x2 = data[2], y2 = data[3], score = data[4];
        int classId = static_cast<int>(data[5]);
        float w = x2 - x1, h = y2 - y1;
        if (score < scoreThreshold_)
            continue;

        float protoMaskParams[32];
        std::copy(data + 6, data + 38, protoMaskParams);

        cv::Mat protoMaskParamsMat(1, 32, CV_32F, protoMaskParams);
        cv::Mat weightedProtoMask;
        cv::gemm(protoMaskParamsMat, output1Mat, 1.0, cv::Mat(), 0, weightedProtoMask);

        cv::Mat reshapedMat = weightedProtoMask.reshape(1, static_cast<int>(protoH));
        cv::Mat sigmoidMat = sigmoid(reshapedMat);

        cv::Rect objMaskRectResized =
            cv::Rect(cv::Point(static_cast<int>(x1 * scaleX), static_cast<int>(y1 * scaleY)),
                     cv::Point(static_cast<int>(x2 * scaleX), static_cast<int>(y2 * scaleY))) &
            cv::Rect(0, 0, static_cast<int>(protoW), static_cast<int>(protoH));
        cv::Mat objMaskROIResized = sigmoidMat(objMaskRectResized).clone();

        cv::Mat objMaskROI;
        cv::resize(objMaskROIResized, objMaskROI, cv::Size(static_cast<int>(w), static_cast<int>(h)), cv::INTER_CUBIC);

        cv::Size blurKernel(3, 3);
        cv::Mat objMaskROIBlurred;
        cv::blur(objMaskROI, objMaskROIBlurred, blurKernel);

        cv::Mat objMaskROIThreshold;
        cv::threshold(objMaskROIBlurred, objMaskROIThreshold, 0.5, 255, cv::THRESH_BINARY);
        objMaskROIThreshold.convertTo(objMaskROIThreshold, CV_8UC1);

        cv::Mat maskMapNetSize = cv::Mat::zeros(cv::Size(modelWidth_, modelHeight_), CV_8UC1);

        cv::Rect tempRect = cv::Rect(cv::Point(static_cast<int>(x1), static_cast<int>(y1)),
                                     cv::Point(static_cast<int>(x2), static_cast<int>(y2))) &
            cv::Rect(0, 0, modelWidth_, modelHeight_);
        if (objMaskROIThreshold.size() != tempRect.size()) {
            cv::resize(objMaskROIThreshold, objMaskROIThreshold, tempRect.size(), cv::INTER_NEAREST);
        }
        objMaskROIThreshold.copyTo(maskMapNetSize(tempRect));

        cv::Mat maskMapImageSize;
        cv::resize(maskMapNetSize, maskMapImageSize, cv::Size(imageWidth_, imageHeight_), 0, 0, cv::INTER_NEAREST);

        YOLOInferResult result;
        result.rect =
            cv::Rect(
                cv::Point(static_cast<int>(x1 / static_cast<float>(modelWidth_) * static_cast<float>(imageWidth_)),
                          static_cast<int>(y1 / static_cast<float>(modelHeight_) * static_cast<float>(imageHeight_))),
                cv::Point(static_cast<int>(x2 / static_cast<float>(modelWidth_) * static_cast<float>(imageWidth_)),
                          static_cast<int>(y2 / static_cast<float>(modelHeight_) * static_cast<float>(imageHeight_)))) &
            cv::Rect(0, 0, imageWidth_, imageHeight_);
        result.mask = maskMapImageSize;
        result.score = score;
        result.classIndex = classId;
        result.index = i;

        inferResults.push_back(result);
    }
    return inferResults;
}
