#include "Serialization.h"

#include "AVManager.h"

#include <charconv>
#include <cstdint>
#include <mutex>
#include <shared_mutex>
#include <string>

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
        std::uint32_t size = 0;

        if (a_intfc->ReadRecordData(size) != sizeof(size)) {
            logger::error("Failed to read serialized record size!");
            return false;
        }

        // A corrupted length must not cause an unbounded allocation.
        constexpr std::uint32_t kMaxJsonSize = 32u * 1024u * 1024u;
        if (size == 0 || size > kMaxJsonSize) {
            logger::error("Invalid serialized JSON size: {} bytes", size);
            return false;
        }

        std::string elem(size, '\0');
        if (a_intfc->ReadRecordData(elem.data(), size) != size) {
            logger::error("Failed to read complete serialized JSON payload!");
            return false;
        }

        logger::debug("Deserialized {}", elem);

        json temporaryJson;
        try {
            temporaryJson = json::parse(elem);
        } catch (const json::exception& e) {
            logger::error("Failed to parse serialized JSON: {}", e.what());
            return false;
        }

        if (!temporaryJson.is_object()) {
            logger::error("Serialized actor values must be a JSON object!");
            return false;
        }

        for (auto& el : temporaryJson.items()) {
            const auto& oldFormIDs = el.key();
            RE::FormID oldFormID = 0;

            // Saved FormIDs use decimal keys. Require a complete, 32-bit value.
            const auto [end, error] = std::from_chars(
                oldFormIDs.data(), oldFormIDs.data() + oldFormIDs.size(), oldFormID, 10);
            if (error != std::errc{} || end != oldFormIDs.data() + oldFormIDs.size()) {
                logger::error("Invalid FormID in serialized actor values: {}", oldFormIDs);
                continue;
            }

            RE::FormID newFormID = 0;
            if (oldFormID != 0 && a_intfc->ResolveFormID(oldFormID, newFormID)) {
                parsedJson[std::to_string(newFormID)] = el.value();
            } else {
                logger::debug(FMT_STRING("Discarded removed form {:X}"), oldFormID);
            }
        }

        return true;
    }

    void RevertCallback(SKSE::SerializationInterface*) { AVManager::GetSingleton()->Revert(); }
}
