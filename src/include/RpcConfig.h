#pragma once

#include <unordered_map>
#include <string>

class RpcConfig
{
public:
    void LoadConfigFile(const char *config_file); // 加载配置文件
    std::string Load(const std::string &key);     // 根据键获取值
private:
    std::unordered_map<std::string, std::string> m_configMap;
    void Trim(std::string &str); // 去除字符串首尾空白字符
};