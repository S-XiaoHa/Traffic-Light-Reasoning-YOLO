#include "ReadInitFile.h"

ReadInitFile::ReadInitFile(string initFilePath) {
    std::map<string, string> param = ReadInitFile::read(initFilePath);
    params = ReadInitFile::paramsMapImpl(param);
}

map<string, string> ReadInitFile::read(string filePath) {
    map<string, string> retMap;
    ifstream in(filePath);
    if (!in.is_open()) {
        std::cout << "Init file read error." << std::endl;
        return retMap;
    }
    string line;
    while (getline(in, line)) {
        if (!line.empty()) {
            if ('#' == line[0]) {
                continue;
            }
            vector<string> v0 = this->split(line, "#");
            vector<string> v = this->split(v0[0], "=");
            if (!v.empty() && v.size() >= 2) {
                retMap.insert(pair<string, string>(this->trim(v[0]), this->trim(v[1])));
            }
            else {
                std::cout << "invalid line : " << line.c_str() << std::endl;
            }
        }
    }
    return retMap;
}

std::vector<std::string> ReadInitFile::split(const std::string& str, const std::string& pattern) {
    char* strc = new char[strlen(str.c_str()) + 1];
    strcpy(strc, str.c_str());
    std::vector<std::string> resultVec;
    char* tmpStr = strtok(strc, pattern.c_str());
    while (tmpStr != NULL) {
        resultVec.emplace_back(tmpStr);
        tmpStr = strtok(NULL, pattern.c_str());
    }
    delete[] strc;
    return resultVec;
}

std::string& ReadInitFile::trim(std::string& s) {
    if (!s.empty()) {
        const string& delim = " \t";
        s.erase(0, s.find_first_not_of(delim));
        s.erase(s.find_last_not_of(delim) + 1);
    }
    return s;
}

/*
 * 参数映射
 * */
InitParam ReadInitFile::paramsMapImpl(std::map<string, string> param) {
    InitParam initParam{};
    initParam.imagetopic = this->trim(param.at("ImageTopic"));
    initParam.sendtracffic_name = this->trim(param.at("SendMsgTopic"));
    initParam.onnx_file_ = this->trim(param.at("onnx_file"));
    initParam.confidence_threshold = stod(this->trim(param.at("Confidence_Threshold")));
    initParam.is_debug = stoi(this->trim(param.at("ISDEBUG")));
    return initParam;
}

const InitParam& ReadInitFile::getParams() const {
    return params;
}

void ReadInitFile::setParams(const InitParam& _params) {
    ReadInitFile::params = _params;
}

void ReadInitFile::printInitParam() {
    this->printInitParam(params);
}

void ReadInitFile::printInitParam(InitParam _params) {
    cout << "image config param : " << endl;
    std::cout << "IMAGE  >>>> :" << _params.imagetopic << std::endl;
    std::cout << "SEND MSG >>>>:" << _params.sendtracffic_name << std::endl;
    std::cout << "ONNX_FILE >>>> :" << _params.onnx_file_ << std::endl;
    std::cout << "CONFIDENCE_THRESHOLD  >>>> :" << _params.confidence_threshold << std::endl;
    std::cout << "IS_DEBUG  >>>> :" << _params.is_debug << std::endl;
}
