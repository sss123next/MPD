#include "Config.hxx"
#include "config/Registry.hxx"
#include "util/ByteSizes.hxx"

static constexpr unsigned CLIENT_TIMEOUT_DEFAULT = 60;
static constexpr std::size_t CLIENT_MAX_COMMAND_LIST_DEFAULT = 2_MiB;
static constexpr std::size_t CLIENT_MAX_OUTPUT_BUFFER_SIZE_DEFAULT = 8_MiB;

Event::Duration client_timeout;
size_t client_max_command_list_size;
size_t client_max_output_buffer_size;

void
client_manager_init()
{
	unsigned client_timeout_s =
		ConfigRegistry::Instance().GetPositive("connection_timeout",
						       CLIENT_TIMEOUT_DEFAULT);
	client_timeout = std::chrono::seconds(client_timeout_s);

	client_max_command_list_size =
		ConfigRegistry::Instance().GetPositive("max_command_list_size",
						       CLIENT_MAX_COMMAND_LIST_DEFAULT / KIBI)
		* KIBI;

	client_max_output_buffer_size =
		ConfigRegistry::Instance().GetPositive("max_output_buffer_size",
						       CLIENT_MAX_OUTPUT_BUFFER_SIZE_DEFAULT / KIBI)
		* KIBI;
}
