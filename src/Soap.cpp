#include "Soap.h"

#include <ctime>
#include <sstream>
#include <vector>
#include <cstring>

std::string SoapBuilder::currentTimeIso8601()
{
    char buf[64];

    std::time_t now = std::time(nullptr);
    struct tm tmUtc;

    gmtime_r(&now, &tmUtc);
    std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tmUtc);

    return buf;
}

std::string SoapBuilder::xmlEscape(const std::string &input)
{
    std::string out;

    for (char c : input) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default: out += c; break;
        }
    }

    return out;
}

std::string SoapBuilder::xmlUnescape(const std::string &input)
{
    std::string out = input;

    struct Pair { const char *from; const char *to; } pairs[] = {
        {"&lt;", "<"},
        {"&gt;", ">"},
        {"&quot;", "\""},
        {"&apos;", "'"},
        {"&amp;", "&"}
    };

    for (const auto &p : pairs) {
        size_t pos = 0;
        while ((pos = out.find(p.from, pos)) != std::string::npos) {
            out.replace(pos, std::strlen(p.from), p.to);
            pos += std::strlen(p.to);
        }
    }

    return out;
}

static void appendEnvelopeStart(std::ostringstream &xml)
{
    xml
    << "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    << "<soap-env:Envelope "
    << "xmlns:soap-env=\"http://schemas.xmlsoap.org/soap/envelope/\" "
    << "xmlns:soap-enc=\"http://schemas.xmlsoap.org/soap/encoding/\" "
    << "xmlns:xsd=\"http://www.w3.org/2001/XMLSchema\" "
    << "xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
    << "xmlns:cwmp=\"urn:dslforum-org:cwmp-1-0\">\n";
}

std::string SoapBuilder::buildInform(const Config &cfg,
                                     const std::string &eventCode)
{
    return buildInform(cfg, std::vector<std::string>{eventCode});
}

std::string SoapBuilder::buildInform(const Config &cfg,
                                     const std::vector<std::string> &eventCodes)
{
    std::string now = currentTimeIso8601();
    std::string root = cfg.rootObject();

    std::vector<std::string> events = eventCodes;
    if (events.empty()) {
        events.push_back("2 PERIODIC");
    }

    std::ostringstream xml;
    appendEnvelopeStart(xml);

    xml
    << "  <soap-env:Header>\n"
    << "    <cwmp:ID soap-env:mustUnderstand=\"1\">1</cwmp:ID>\n"
    << "  </soap-env:Header>\n"
    << "  <soap-env:Body>\n"
    << "    <cwmp:Inform>\n"
    << "      <DeviceId>\n"
    << "        <Manufacturer>" << xmlEscape(cfg.manufacturer) << "</Manufacturer>\n"
    << "        <OUI>" << xmlEscape(cfg.oui) << "</OUI>\n"
    << "        <ProductClass>" << xmlEscape(cfg.productClass) << "</ProductClass>\n"
    << "        <SerialNumber>" << xmlEscape(cfg.serialNumber) << "</SerialNumber>\n"
    << "      </DeviceId>\n"
    << "      <Event soap-enc:arrayType=\"cwmp:EventStruct[" << events.size() << "]\">\n";

    for (const auto &eventCode : events) {
        xml
        << "        <EventStruct>\n"
        << "          <EventCode>" << xmlEscape(eventCode) << "</EventCode>\n"
        << "          <CommandKey></CommandKey>\n"
        << "        </EventStruct>\n";
    }

    xml
    << "      </Event>\n"
    << "      <MaxEnvelopes>1</MaxEnvelopes>\n"
    << "      <CurrentTime>" << now << "</CurrentTime>\n"
    << "      <RetryCount>0</RetryCount>\n"
    << "      <ParameterList soap-enc:arrayType=\"cwmp:ParameterValueStruct[9]\">\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "DeviceInfo.Manufacturer</Name>\n"
    << "          <Value xsi:type=\"xsd:string\">" << xmlEscape(cfg.manufacturer) << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "DeviceInfo.ManufacturerOUI</Name>\n"
    << "          <Value xsi:type=\"xsd:string\">" << xmlEscape(cfg.oui) << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "DeviceInfo.ProductClass</Name>\n"
    << "          <Value xsi:type=\"xsd:string\">" << xmlEscape(cfg.productClass) << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "DeviceInfo.SerialNumber</Name>\n"
    << "          <Value xsi:type=\"xsd:string\">" << xmlEscape(cfg.serialNumber) << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "ManagementServer.PeriodicInformEnable</Name>\n"
    << "          <Value xsi:type=\"xsd:boolean\">" << (cfg.periodicEnable ? 1 : 0) << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "ManagementServer.PeriodicInformInterval</Name>\n"
    << "          <Value xsi:type=\"xsd:unsignedInt\">" << cfg.periodicInterval << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "ManagementServer.ConnectionRequestURL</Name>\n"
    << "          <Value xsi:type=\"xsd:string\">" << xmlEscape(cfg.connectionRequestUrl) << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "ManagementServer.ConnectionRequestUsername</Name>\n"
    << "          <Value xsi:type=\"xsd:string\">" << xmlEscape(cfg.connectionRequestUsername) << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "        <ParameterValueStruct>\n"
    << "          <Name>" << root << "ManagementServer.ConnectionRequestPassword</Name>\n"
    << "          <Value xsi:type=\"xsd:string\">" << xmlEscape(cfg.connectionRequestPassword) << "</Value>\n"
    << "        </ParameterValueStruct>\n"

    << "      </ParameterList>\n"
    << "    </cwmp:Inform>\n"
    << "  </soap-env:Body>\n"
    << "</soap-env:Envelope>\n";

    return xml.str();
}

// Extract the CWMP ID from the SOAP XML
std::string SoapBuilder::extractCwmpId(const std::string &xml)
{
    const std::string openTag = "<cwmp:ID";
    const std::string closeTag = "</cwmp:ID>";

    size_t start = xml.find(openTag);
    if (start == std::string::npos) {
        return "1";
    }

    start = xml.find(">", start);
    if (start == std::string::npos) {
        return "1";
    }

    start += 1;

    size_t end = xml.find(closeTag, start);
    if (end == std::string::npos) {
        return "1";
    }

    return xml.substr(start, end - start);
}

std::string SoapBuilder::detectRpcMethod(const std::string &xml)
{
    if (xml.find("SetParameterValues") != std::string::npos) {
        return "SetParameterValues";
    }
    if (xml.find("GetParameterValues") != std::string::npos) {
        return "GetParameterValues";
    }
    if (xml.find("GetParameterNames") != std::string::npos) {
        return "GetParameterNames";
    }
    if (xml.find("GetRPCMethods") != std::string::npos) {
        return "GetRPCMethods";
    }

    return "";
}

// Extract parameter names from the SOAP XML
std::vector<std::string> SoapBuilder::extractParameterNames(const std::string &xml)
{
    std::vector<std::string> names;

    size_t pos = 0;
    while (true) {
        size_t start = xml.find("<string", pos);
        if (start == std::string::npos) {
            break;
        }

        start = xml.find(">", start);
        if (start == std::string::npos) {
            break;
        }

        start += 1;

        size_t end = xml.find("</string>", start);
        if (end == std::string::npos) {
            break;
        }

        std::string name = xmlUnescape(xml.substr(start, end - start));
        names.push_back(name);
        pos = end + std::string("</string>").length();
    }

    return names;
}

std::string SoapBuilder::getTagText(const std::string &xml,
                                    const std::string &tagName,
                                    size_t from,
                                    size_t to)
{
    std::string open = "<" + tagName;
    std::string close = "</" + tagName + ">";

    size_t start = xml.find(open, from);
    if (start == std::string::npos || start >= to) {
        return "";
    }

    start = xml.find(">", start);
    if (start == std::string::npos || start >= to) {
        return "";
    }

    start += 1;

    size_t end = xml.find(close, start);
    if (end == std::string::npos || end > to) {
        return "";
    }

    return xmlUnescape(xml.substr(start, end - start));
}

std::vector<SetParameterValueStruct> SoapBuilder::extractSetParameterValues(const std::string &xml)
{
    std::vector<SetParameterValueStruct> values;

    const std::string openStruct = "<ParameterValueStruct";
    const std::string closeStruct = "</ParameterValueStruct>";

    size_t pos = 0;
    while (true) {
        size_t start = xml.find(openStruct, pos);
        if (start == std::string::npos) {
            break;
        }

        size_t end = xml.find(closeStruct, start);
        if (end == std::string::npos) {
            break;
        }

        size_t structEnd = end + closeStruct.length();

        SetParameterValueStruct item;
        item.name = getTagText(xml, "Name", start, structEnd);
        item.value = getTagText(xml, "Value", start, structEnd);

        size_t valueTag = xml.find("<Value", start);
        if (valueTag != std::string::npos && valueTag < structEnd) {
            size_t typePos = xml.find("xsi:type=\"", valueTag);
            if (typePos != std::string::npos && typePos < structEnd) {
                typePos += std::string("xsi:type=\"").length();
                size_t typeEnd = xml.find("\"", typePos);
                if (typeEnd != std::string::npos && typeEnd < structEnd) {
                    item.type = xml.substr(typePos, typeEnd - typePos);
                }
            }
        }

        if (!item.name.empty()) {
            values.push_back(item);
        }

        pos = structEnd;
    }

    return values;
}

std::string SoapBuilder::buildGetRPCMethodsResponse(const std::string &id)
{
    std::ostringstream xml;
    appendEnvelopeStart(xml);

    xml
    << "  <soap-env:Header>\n"
    << "    <cwmp:ID soap-env:mustUnderstand=\"1\">" << xmlEscape(id) << "</cwmp:ID>\n"
    << "  </soap-env:Header>\n"
    << "  <soap-env:Body>\n"
    << "    <cwmp:GetRPCMethodsResponse>\n"
    << "      <MethodList soap-enc:arrayType=\"xsd:string[4]\">\n"
    << "        <string>GetRPCMethods</string>\n"
    << "        <string>GetParameterNames</string>\n"
    << "        <string>GetParameterValues</string>\n"
    << "        <string>SetParameterValues</string>\n"
    << "      </MethodList>\n"
    << "    </cwmp:GetRPCMethodsResponse>\n"
    << "  </soap-env:Body>\n"
    << "</soap-env:Envelope>\n";

    return xml.str();
}

std::string SoapBuilder::buildGetParameterNamesResponse(
    const std::string &id,
    const std::vector<ParameterValue> &params)
{
    std::ostringstream xml;
    appendEnvelopeStart(xml);

    xml
    << "  <soap-env:Header>\n"
    << "    <cwmp:ID soap-env:mustUnderstand=\"1\">" << xmlEscape(id) << "</cwmp:ID>\n"
    << "  </soap-env:Header>\n"
    << "  <soap-env:Body>\n"
    << "    <cwmp:GetParameterNamesResponse>\n"
    << "      <ParameterList soap-enc:arrayType=\"cwmp:ParameterInfoStruct[" << params.size() << "]\">\n";

    for (const auto &p : params) {
        xml
        << "        <ParameterInfoStruct>\n"
        << "          <Name>" << xmlEscape(p.name) << "</Name>\n"
        << "          <Writable>" << (p.writable ? 1 : 0) << "</Writable>\n"
        << "        </ParameterInfoStruct>\n";
    }

    xml
    << "      </ParameterList>\n"
    << "    </cwmp:GetParameterNamesResponse>\n"
    << "  </soap-env:Body>\n"
    << "</soap-env:Envelope>\n";

    return xml.str();
}

std::string SoapBuilder::buildGetParameterValuesResponse(
    const std::string &id,
    const std::vector<ParameterValue> &values)
{
    std::ostringstream xml;
    appendEnvelopeStart(xml);

    xml
    << "  <soap-env:Header>\n"
    << "    <cwmp:ID soap-env:mustUnderstand=\"1\">" << xmlEscape(id) << "</cwmp:ID>\n"
    << "  </soap-env:Header>\n"
    << "  <soap-env:Body>\n"
    << "    <cwmp:GetParameterValuesResponse>\n"
    << "      <ParameterList soap-enc:arrayType=\"cwmp:ParameterValueStruct[" << values.size() << "]\">\n";

    for (const auto &v : values) {
        xml
        << "        <ParameterValueStruct>\n"
        << "          <Name>" << xmlEscape(v.name) << "</Name>\n"
        << "          <Value xsi:type=\"" << xmlEscape(v.type) << "\">" << xmlEscape(v.value) << "</Value>\n"
        << "        </ParameterValueStruct>\n";
    }

    xml
    << "      </ParameterList>\n"
    << "    </cwmp:GetParameterValuesResponse>\n"
    << "  </soap-env:Body>\n"
    << "</soap-env:Envelope>\n";

    return xml.str();
}

std::string SoapBuilder::buildSetParameterValuesResponse(const std::string &id,
                                                         int status)
{
    std::ostringstream xml;
    appendEnvelopeStart(xml);

    xml
    << "  <soap-env:Header>\n"
    << "    <cwmp:ID soap-env:mustUnderstand=\"1\">" << xmlEscape(id) << "</cwmp:ID>\n"
    << "  </soap-env:Header>\n"
    << "  <soap-env:Body>\n"
    << "    <cwmp:SetParameterValuesResponse>\n"
    << "      <Status>" << status << "</Status>\n"
    << "    </cwmp:SetParameterValuesResponse>\n"
    << "  </soap-env:Body>\n"
    << "</soap-env:Envelope>\n";

    return xml.str();
}

std::string SoapBuilder::buildFaultResponse(const std::string &id,
                                            int faultCode,
                                            const std::string &faultString)
{
    std::ostringstream xml;
    appendEnvelopeStart(xml);

    xml
    << "  <soap-env:Header>\n"
    << "    <cwmp:ID soap-env:mustUnderstand=\"1\">" << xmlEscape(id) << "</cwmp:ID>\n"
    << "  </soap-env:Header>\n"
    << "  <soap-env:Body>\n"
    << "    <soap-env:Fault>\n"
    << "      <faultcode>Client</faultcode>\n"
    << "      <faultstring>CWMP fault</faultstring>\n"
    << "      <detail>\n"
    << "        <cwmp:Fault>\n"
    << "          <FaultCode>" << faultCode << "</FaultCode>\n"
    << "          <FaultString>" << xmlEscape(faultString) << "</FaultString>\n"
    << "        </cwmp:Fault>\n"
    << "      </detail>\n"
    << "    </soap-env:Fault>\n"
    << "  </soap-env:Body>\n"
    << "</soap-env:Envelope>\n";

    return xml.str();
}
