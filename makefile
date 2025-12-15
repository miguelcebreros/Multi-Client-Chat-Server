build: chat_server chat_client

chat_server: chat_server.c
	gcc chat_server.c -pthread -o chat_server

chat_client: chat_client.c
	gcc chat_client.c -pthread -o chat_client

clean:
	rm chat_server chat_client chat_history
