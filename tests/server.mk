include Makefile

.PHONY: test-server
test-server: smw smw_assets.dat
	@mkdir -p tests/bin
	$(CC) -O1 -Wall -Werror -I. -Isrc tests/server_save.c $(OW_SRCS) -o tests/bin/server_save
	$(PYTHON) tests/dedicated_server.py
	$(PYTHON) tests/server_commands.py
	$(PYTHON) tests/server_chat.py
	$(PYTHON) tests/mcp_update_test.py
	$(PYTHON) tests/server_access.py
