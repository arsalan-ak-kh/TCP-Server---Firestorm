**Overview :**
This project implements a C++ TCP server that listens for incoming data on port 5733, identifies and extracts CTFS packets from the TCP byte stream, forwards non-CTFS/operational data to a service running on 127.0.0.1:5744, and reconstructs a PDF from the extracted CTFS packet payloads.

**The code can be compiled using g++ :**

```g++ [filename].cpp -o[custom server name]```
for example 

```g++ server.cpp -o server```

And then to run the program : 

`./server`
