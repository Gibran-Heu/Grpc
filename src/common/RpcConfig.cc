#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>

#include "RpcConfig.h"

void RpcConfig::Trim(std::string &str)
{
  int start = str.find_first_not_of(" \t\r\n");
  if (start != -1)
  {
    str = str.substr(start);
  }
  int end = str.find_last_not_of(" \t\r\n");
  if (end != -1)
  {
    str = str.substr(0, end + 1);
  }
}

void RpcConfig::LoadConfigFile(const char *config_file)
{
  std::unique_ptr<FILE, decltype(&fclose)> pf(fopen(config_file, "r"), &fclose);
  if (pf == nullptr)
  {
    exit(EXIT_FAILURE);
  }
  char buf[1024];
  while (fgets(buf, 1024, pf.get()) != nullptr)
  {
    std::string line(buf);
    Trim(line);
    if (line.empty() || line[0] == '#')
      continue;
    int pos = line.find("=");
    if (pos != -1)
    {
      std::string key = line.substr(0, pos);
      std::string value = line.substr(pos + 1);
      Trim(key);
      Trim(value);
      m_configMap[key] = value;
    }
  }
}

std::string RpcConfig::Load(const std::string &key)
{
  auto it = m_configMap.find(key);
  if (it != m_configMap.end())
  {
    return it->second;
  }
  return "";
}
