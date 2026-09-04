// Solution by Arsalan
// VERSION
//


#include <arpa/inet.h>
#include <cstdio>
#include <cstring>
#include <iostream>
#include <map>
#include <netinet/in.h>
#include <sys/socket.h> 
#include <unistd.h>
#include <vector>
#include <cstdint>







bool send_all(int socket_fd,const char* data,unsigned int length)
{
    unsigned int total_sent = 0;

    while (total_sent < length)
    {
        ssize_t bytes_sent = send(socket_fd,data + total_sent,length - total_sent,MSG_NOSIGNAL);

        if (bytes_sent < 0)
        {
            perror("send");
            return false;
        }

        if (bytes_sent == 0)
        {
            std::cerr
                << "send() returned 0\n";

            return false;
        }

        total_sent += static_cast<unsigned int>(bytes_sent);
    }

    return true;
}


// =================
// CONNECT TO 127.0.0.1:5744
// =================

int connect_to_5744()
{
    int forward_socket =socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);

    if (forward_socket < 0)
    {
        perror("socket for 5744");
        return -1;
    }

    sockaddr_in forward_addr{};
    forward_addr.sin_family =AF_INET;
    forward_addr.sin_port =htons(5744);
    forward_addr.sin_addr.s_addr =htonl(INADDR_LOOPBACK);
    
    if (connect(forward_socket,reinterpret_cast<sockaddr*>(&forward_addr),sizeof(forward_addr)) < 0)
    {
        perror("issue with connectting to 5744"); // Failure mode ref : https://man7.org/linux/man-pages/man2/connect.2.html
        close(forward_socket);
        return -1; // -1 will indicate failure to connect , follows normal conventions
    }

    return forward_socket;
}



bool forward_data(int& forward_socket,const char* data,unsigned int length)
{
    if (length == 0)
    {
        return true;
    }

    // ======
    // Make sure we have a connection.
    // ======

    if (forward_socket < 0)
    {
        std::cout<< "[5744] No connection. Connecting...\n";

        forward_socket =connect_to_5744();

        if (forward_socket < 0)
        {
            return false;
        }
    }

    // =====
    // First attempt.
    // =====

    if (send_all(forward_socket,data,length))
    {
        std::cout << "Data sent to 5744 \n";
        return true; // if data is sent correctly leave the fct
    }
    else
    {
        close(forward_socket);
        forward_socket = -1;

        std::cout << "Data NOT SENT , Another attempt to reconnect \n";

        forward_socket =connect_to_5744();

        if (forward_socket < 0)
        {
            std::cout << "Reconnect failed.\n";
            return false;
        }

        if (send_all(forward_socket,data,length))
        {
            std::cout << "Data sent to 5744 after reconnect.\n";
            return true;
        }
        else // did not send after reconnect
        {
            std::cout << "Data NOT SENT ! \n";
            return false;
        }
    }

    return true;
}



unsigned int find_ctfs(const std::vector<char>& stream_buffer)
{
    const unsigned int CTFS_SIZE = 4;

    unsigned int buffer_size = static_cast<unsigned int>(stream_buffer.size());

    if (buffer_size < CTFS_SIZE)
    {
        return buffer_size; // to small to have CTFS buffer 
    }

    for (unsigned int i = 0;i + CTFS_SIZE <= buffer_size;++i)
    {
        if (std::memcmp(stream_buffer.data() + i,"CTFS",CTFS_SIZE) == 0) // looks for the full CTFS marker
        {
            return i;
        }
    }

    //std::cout << "[CTFS] No CTFS found in buffer.\n";
    return buffer_size;
}





int main()
{
    // =============
    // 1. CREATE TCP SOCKET
    //
    // This socket receives traffic on port 5733. AF_INET = IPv4 , SOCK_STREAM = Byte stream ( property of TCP ) , IPPROTO_TCP = TCP
    // =============

    int TCP_socket =socket(AF_INET,SOCK_STREAM,IPPROTO_TCP);

    if (TCP_socket < 0)
    {
        perror("Failed to create socket"); // Failure mode for errno ref : https://man7.org/linux/man-pages/man2/socket.2.html
        return 1;
    }


    // =============
    // 2. ALLOW PORT REUSE
    // =============
    /*
    int opt = 1;


    if (setsockopt(TCP_socket,SOL_SOCKET,SO_REUSEADDR,&opt,sizeof(opt)) < 0)
    {
        perror("setsockopt failure "); //Failure mode for erno ref :https://man7.org/linux/man-pages/man2/setsockopt.2.html

        close(TCP_socket);

        return 1;
    }
    */

    // =============
    // 3. CREATE SERVER ADDRESS
    // =================

    sockaddr_in server_addr{};

    server_addr.sin_family = AF_INET; // IPv4

    server_addr.sin_addr.s_addr =INADDR_ANY; // Listen to all traffic on 5733 regardless of which IP 

    server_addr.sin_port = htons(5733); // Listen on port 5733


    // =============
    // 4. BIND - When traffic is recieved on 5733 gives it to our program
    // =============

    if (bind(TCP_socket,reinterpret_cast<sockaddr*>(&server_addr),sizeof(server_addr)) < 0) // ref : https://codezup.com/c-networking-guide/
    {
        perror("bind failure"); // Failure mode for errno ref : https://man7.org/linux/man-pages/man2/bind.2.html

        close(TCP_socket);

        return 1;
    }


    // =============
    // 5. LISTEN - Turn the TCP socket into passive listening socket , waiting for incoming connections
    // =============

    if (listen(TCP_socket,SOMAXCONN) < 0) // SOMAXCONN = use the default maximum number of pending connections
    {
        perror("listen failure"); // Failure mode for errno ref : https://man7.org/linux/man-pages/man2/listen.2.html

        close(TCP_socket);

        return 1;
    }


    std::cout
        << "\n=============\n";

    std::cout
        << "Listening on port 5733\n";

    std::cout
        << "===============\n";


    // =============
    // 6. Accept a connection on a socket ( only one at a time )
    // =============

    sockaddr_in client_address{}; // initally will be zeroed , if client is accepted it gets filled by kernel

    socklen_t client_len = sizeof(client_address); 

    int client_socket = accept(TCP_socket,reinterpret_cast<sockaddr*>(&client_address),&client_len);

    if (client_socket < 0)
    {
        perror("accept"); // Failure mode for errno ref : https://man7.org/linux/man-pages/man2/accept.2.html

        close(TCP_socket);

        return 1;
    }


    std::cout
        << "\n[5733] Accepted a connection\n";


    // =============
    // 7. FORWARDING SOCKET
    //
    // -1 means not currently connected to 5744.
    // =============

    int forward_socket = -1;


    // =============
    // 8. CTFS PACKET STORAGE
    //
    // sequence number -> payload
    // =============

    std::map<uint16_t,std::vector<char>> packets; // ref : https://en.cppreference.com/w/cpp/container/map


    // =============
    // 9. TCP STREAM BUFFER
    //
    // TCP is a byte stream.
    //
    // recv() does NOT preserve application packet boundaries.
    // =================

    std::vector<char> stream_buffer; // TCP stream buffer ( will hold all incoming data )

    char recv_buffer[4096]; // Receiving temp buffer for incoming data


    // =============
    // CTFS FORMAT
    //
    //     0 - 3     "CTFS"
    //     4 - 5     sequence
    //     6 - 7     payload length
    //     8 - 15    remaining header
    //     16+       payload
    
    // =============

    const unsigned int HEADER_SIZE = 16;


    // =============
    // 10. RECEIVE LOOP
    // =============

    bool recieving = true;

    while (recieving)
    {
        // =========
        // RECEIVE TCP DATA
        // =========

        ssize_t bytes_read = recv(client_socket,recv_buffer,sizeof(recv_buffer),0);

        // =========
        // RECV ERROR
        // =========

        if (bytes_read < 0)
        {
            perror("recv");
            break;
        }


        // =========
        // CLIENT CLOSED
        // =========

        if (bytes_read == 0)
        {
            std::cout
                << "[5733] Client disconnected\n";

            break;
        }

        // =========
        // ADD DATA in RECV BUFFER TO STREAM BUFFER
        // =========

        stream_buffer.insert(stream_buffer.end(),recv_buffer,recv_buffer + bytes_read);

        // =========
        // PROCESS EVERYTHING CURRENTLY AVAILABLE
        // =========

        while (true)
        {
            // =====
            // FIND CTFS
            // =====

            unsigned int ctfs_position = find_ctfs(stream_buffer);

            unsigned int buffer_size =static_cast<unsigned int>(stream_buffer.size());

            // =====
            // Option 1 :CTFS NOT FOUND
            // =====

            if (ctfs_position ==buffer_size) // No CTFS found therefor operational data
            {
                if (buffer_size > 3)
                {
                    unsigned int forward_size = buffer_size - 3;

                    // =========================================
                    // FORWARD OPERATIONAL DATA
                    // =========================================

                    if (!forward_data(forward_socket,stream_buffer.data(),forward_size))
                    {
                        std::cout<< "[ERROR] Forwarding operational data failed.\n";

                        // break out of recv loop 
                        recieving = false; 
                        break;
                    }


                    // =========================================
                    // REMOVE the operational data forwarded to 5744
                    // =========================================

                    stream_buffer.erase(stream_buffer.begin(),stream_buffer.begin() + forward_size);
                }

                break; // you need to wait for more data to come through
            }


            // =====
            // CASE B:
            //
            // CTFS WAS FOUND [ packet = [maybe some op ] + header + payload]
            // =====

            if (ctfs_position > 0) // forward the data before CTFS header 
            {
                // =============================================
                // FORWARD DATA BEFORE CTFS
                // =============================================

                if (!forward_data(forward_socket,stream_buffer.data(),ctfs_position))
                {
                    recieving = false;
                    break;
                }


                // =============================================
                // REMOVE FORWARDED DATA [ packet = header + payload]
                // =============================================

                stream_buffer.erase(stream_buffer.begin(),stream_buffer.begin() + ctfs_position);
            }


            // =====
            // CHECK COMPLETE HEADER - we could | 50 bytes OP + 4 bytes of CTFS , meaning incomplete 
            // =====

            if (static_cast<unsigned int>(stream_buffer.size()) < HEADER_SIZE)
            {
                break; // need to continue recieving
            }


            // =====
            // EXTRACT SEQUENCE
            //
            // Bytes 4-5.
            // =====

            uint16_t raw_sequence{}; // 2 bytes 

            std::memcpy(&raw_sequence,stream_buffer.data() + 4,sizeof(raw_sequence)); // given that CTFS is at position 0 , then seq is at 4 . 

            uint16_t sequence =ntohs(raw_sequence); // ensure correct interpretation of seq bytes.


            // =====
            // EXTRACT PAYLOAD LENGTH
            //
            // Bytes 6-7.
            // =====

            uint16_t raw_length{};

            std::memcpy(&raw_length,stream_buffer.data() + 6,sizeof(raw_length));

            uint16_t payload_length =ntohs(raw_length);

            // =====
            // CALCULATE COMPLETE PACKET SIZE
            // =====

            unsigned int complete_packet_size = HEADER_SIZE + static_cast<unsigned int>(payload_length);

            // =====
            // CHECK COMPLETE PACKET - got complete header but not full payload
            // =====

            if (static_cast<unsigned int>(stream_buffer.size()) < complete_packet_size)
            {
                break; // need to recieve rest of payload
            }

            // =====
            // EXTRACT PAYLOAD
            // =====

            std::vector<char> payload(stream_buffer.begin() + HEADER_SIZE,stream_buffer.begin() + complete_packet_size);

            // =====
            // MAke sure that the payload is all here 
            // =====

            if (static_cast<unsigned int>(payload.size()) != static_cast<unsigned int>(payload_length))
            {
                std::cout<< "[ERROR] Payload size mismatch!\n";
                recieving = false;
                break;
            }

            // =====
            // STORE PAYLOAD
            // =====

            packets[sequence] = payload; // organise payloads by sequence num 


            // =====
            // REMOVE COMPLETE CTFS PACKET
            // =====

            stream_buffer.erase(stream_buffer.begin(),stream_buffer.begin() + complete_packet_size);
        }
    }


    if (!stream_buffer.empty()) // if theres any more char in the buffer
    {
        // -----------------------------------------------------
        // Forward all the leftover bytes.
        // -----------------------------------------------------

        unsigned int leftover_size = static_cast<unsigned int>(stream_buffer.size());

        if (!forward_data(forward_socket,stream_buffer.data(),leftover_size))
        {
            std::cout << "Left overs not sent";
        }
        else
        {
            std::cout<< "\n[LEFTOVER DATA FORWARDED]\n";
        }


        // -----------------------------------------------------
        // Clear buffer after successful forwarding.
        // -----------------------------------------------------

        stream_buffer.clear();
    }


    // =============
    // 13. RECONSTRUCT PDF
    // =============

    FILE* pdf =std::fopen("Output.pdf","wb");

    if (pdf == nullptr)
    {
        std::cerr << "[PDF] Error opening Output.pdf\n";

        if (forward_socket >= 0)
        {
            close(forward_socket);
        }

        close(client_socket);
        close(TCP_socket);

        return 1;
    }


    // =============
    // std::map SORTS SEQUENCE NUMBERS AUTOMATICALLY
    // =============

    for (const auto& packet : packets)
    {
        const std::vector<char>& payload =packet.second;

        size_t bytes_written =std::fwrite(payload.data(),1,payload.size(),pdf);

        if (bytes_written !=payload.size())
        {
            std::cerr<< "[PDF] Error writing PDF\n";
            std::fclose(pdf);

            if (forward_socket >= 0)
            {
                close(forward_socket);
            }

            close(client_socket);

            close(TCP_socket);

            return 1;
        }
    }


    // =============
    // 14. CLOSE PDF
    // =============

    std::fclose(pdf);

    // =============
    // 15. CLEAN UP
    // =============

    if (forward_socket >= 0)
    {
        close(forward_socket);
    }

    close(client_socket);

    close(TCP_socket);

    std::cout
        << "[PROGRAM] Finished.\n";

    return 0;
}
