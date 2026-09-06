#include "Serialization.h"

#include "AVManager.h"

namespace Serialization {
    void SaveCallback(SKSE::SerializationInterface* a_intfc) {
        auto avManager = AVManager::GetSingleton();
        std::lock_guard<std::shared_mutex> lock(avManager->mtx);

        if (!avManager->SerializeSave(a_intfc, Serialization::kUniqueID, Serialization::kSerializationVersion)) {
            logger::error("Failed to save actor values!");
        }
    }

    void LoadCallback(SKSE::SerializationInterface* a_intfc) {
        auto avManager = AVManager::GetSingleton();
        std::lock_guard<std::shared_mutex> lock(avManager->mtx);

        uint32_t type;
        uint32_t version;
        uint32_t length;

        while (a_intfc->GetNextRecordInfo(type, version, length)) {
            if (version != Serialization::kSerializationVersion) {
                logger::error("Loaded data is out of date!");
                continue;
            }

            switch (type) {
                case Serialization::kUniqueID:
                    if (!avManager->DeserializeLoad(a_intfc)) {
                        logger::info("Failed to load actor values!");
                    }
                    break;

                default:
                    logger::error("Unrecognized signature type! {}", type);
                    break;
            }
        }
    }

    bool Save(SKSE::SerializationInterface* a_intfc, json& root) {
        const std::string elem = root.dump();
        const auto size = static_cast<uint32_t>(elem.size());

        if (!a_intfc->WriteRecordData(size)) {
            logger::error("Failed to write size of record data!");
            return false;
        }

        if (!a_intfc->WriteRecordData(elem.data(), size)) {
            logger::error("Failed to write element!");
            return false;
        }

        logger::debug("Serialized {}", elem);
        return true;
    }

    bool Load(SKSE::SerializationInterface* a_intfc, json& parsedJson) {
        uint32_t size;

        if (!a_intfc->ReadRecordData(size)) {
            logger::error("Failed to load size!");
            return false;
        }

        std::string elem;
        elem.resize(size);

        if (!a_intfc->ReadRecordData(elem.data(), size)) {
            logger::error("Failed to load element!");
            return false;
        }

        logger::debug("Deserialized {}", elem);

        json temporaryJson = json::parse(elem);

        for (auto& el : temporaryJson.items()) {
            std::string oldFormIDs = el.key();

            try {
                RE::FormID oldFormID = static_cast<RE::FormID>(std::stoul(oldFormIDs));

                RE::FormID newFormID = 0;

                if (oldFormID != 0 && a_intfc->ResolveFormID(oldFormID, newFormID)) {
                    std::string newFormIDs = std::to_string(newFormID);
                    parsedJson[newFormIDs] = temporaryJson[oldFormIDs];

                } else {
                    logger::debug(FMT_STRING("Discarded removed form {:X}"), oldFormID);
                }

            } catch (const std::invalid_argument&) {
                logger::error("Bad input: std::invalid_argument thrown");

            } catch (const std::out_of_range&) {
                logger::error("Integer overflow: std::out_of_range thrown");
            }
        }

        return true;
    }

    void RevertCallback(SKSE::SerializationInterface*) { AVManager::GetSingleton()->Revert(); }
}
