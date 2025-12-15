# Terminal Messenger
  
## Program Setup

1. Ensure GCC is installed
2. Build the server and client using `make`
3. Open two or more terminals
4. Start the server
	```bash
	./chat_server
5. Start one or more clients
	```bash
	./chat_client
6. Enter a username when prompted and begin chatting

## Features

- [x] Multi-client TCP chat using sockets
- [x] Concurrent client handling via POSIX threads
- [x] Real-time message broadcasting
- [x] Client connect and disconnect notifications
- [x] Persistent chat logging to file
- [x] Server shutdown command (`SHUTDOWN`)

## Design Patterns

- Thread-per-client model:
	- Each connected client is handled by a dedicated thread using `pthread_create`
- Producer–Consumer style messaging:
	- Client threads read input and broadcast messages to other connected clients
- Synchronization:
	- Mutexes (`pthread_mutex_t`) protect shared resources such as client state and chat history
- Client lifecycle management:
	- Clients are added, tracked, and removed safely using a shared client registry
 
## Output

*The following images demonstrate active client connections, real-time messaging, and server-side logging.*

*Server running and listening for incoming client connections.*

<img width="1303" height="658" alt="chat_server-running" src="https://github.com/user-attachments/assets/9a984993-c4ab-4376-ac91-01f9523d82e4" /> 

*Client 1 connected to the server and sending messages.*
 
<img width="1115" height="658" alt="chat_client-User1" src="https://github.com/user-attachments/assets/27c4af72-31ac-4af1-85d9-866e53f4cd69" />  

*Client 2 connected concurrently, demonstrating multi-client messaging.* 

<img width="1115" height="658" alt="chat_client-User2" src="https://github.com/user-attachments/assets/33160c20-0448-4060-bf8c-e5cb4480e3dd" /> 

*Server-side log showing message broadcasting and client disconnects.*

<img width="1115" height="658" alt="chat_server-final" src="https://github.com/user-attachments/assets/88e36a62-5679-407d-baee-bc6eb857ccca" />
