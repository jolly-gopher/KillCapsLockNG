using namespace SKSE;

std::string asHexAddress(uint64_t decAddress) { return std::format("{:x}", decAddress); }

std::string_view runtimeToString(REL::Module::Runtime a_runtime) {
    switch (a_runtime) {
        case REL::Module::Runtime::AE: return "AE";
        case REL::Module::Runtime::SE: return "SE";
        case REL::Module::Runtime::VR: return "VR";
        default: return "Unknown";
    }
}

static void ApplyPatch(REL::Module::Runtime runtime, uint64_t baseAddress)
{
	// First address identifier is 1.5.97, second 1.6+
	auto location = REL::RelocationID(67472, 68782).address(); // Get address of function: BSWin32KeyboardDevice::Process_140C1A130 (1.5.97)

	if (runtime == REL::Module::Runtime::AE)
	{
		location += 0x250; // Original Instruction [1.6.640: 140C53020, 1.6.1170: 140cde200]
	}
	else if (runtime == REL::Module::Runtime::SE)
	{
		location += 0x1BB;
	}

	// Sanity check: verify the instruction to be replaced is SETZ AL (0F 94 C0)
	std::array<uint8_t, 3> expected = {0x0F, 0x94, 0xC0};
	std::array<uint8_t, 3> actual;
	std::memcpy(actual.data(), reinterpret_cast<const void *>(location), 3);

	if (actual != expected)
	{
		logger::error("Sanity check failed at {}. Expected bytes: {:02X} {:02X} {:02X}, got: {:02X} {:02X} {:02X}. Aborting patch...",
					  asHexAddress(location), expected[0], expected[1], expected[2], actual[0], actual[1], actual[2]);
		return;
	}

	// Check successful
	logger::info("Replacing instructions at address: {} [{}]", asHexAddress(location), asHexAddress(location - baseAddress));

	// This means "xor al, al" - A way to zero a register (In this case the capslock flag - Ensuring that it is
	// always set to FALSE). We also pad the instructions with one byte of noop (0x90) since the replacement is
	// shorter than the original.
	uint_fast8_t assemblyHex[] = {0x30, 0xC0, 0x90};
	std::span<uint_fast8_t> instructions(assemblyHex);

	//"setz al" replaced by "xor al, al"
	REL::safe_write(location, instructions);
	logger::info("Patch applied successfully.");
}

static bool RunPreChecks(REL::Module::Runtime runtime)
{
	if (runtime == REL::Module::Runtime::VR)
	{
		logger::info("This mod is incompatible with Skyrim VR. Aborting...");
		return false;
	}

	return true;
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface *a_skse)
{
	SKSE::Init(a_skse);

	const auto *plugin = PluginDeclaration::GetSingleton();
	auto version = plugin->GetVersion();

	auto runtime = REL::Module::GetRuntime();
	uint64_t baseAddress = (uint64_t)GetModuleHandleA("SkyrimSE.exe");

	logger::info("Runtime: {} Base address: {}", runtimeToString(runtime), asHexAddress(baseAddress));

	if (RunPreChecks(runtime))
	{
		ApplyPatch(runtime, baseAddress);
	}

	return true;
}