#pragma once
#include <onnxruntime_cxx_api.h>
#include "Bricks.h"
// The real model; the answer comes after `delay` frames, as a queue of men in the game makes it come late. One per man.
struct Brain { Ort::Env env{ORT_LOGGING_LEVEL_ERROR,"m"}; Ort::SessionOptions o; std::unique_ptr<Ort::Session> s; std::vector<std::string> in,out; int runs=0;
 Brain(const char*f,int th=1){ o.SetIntraOpNumThreads(th); s=std::make_unique<Ort::Session>(env,f,o); Ort::AllocatorWithDefaultOptions a; for(size_t i=0;i<s->GetInputCount();++i)in.push_back(s->GetInputNameAllocated(i,a).get()); for(size_t i=0;i<s->GetOutputCount();++i)out.push_back(s->GetOutputNameAllocated(i,a).get()); }
 void solve(const PeakCore::BrickAsk&q0,PeakCore::BrickAnswer&an){ auto q=q0; ++runs; auto m=Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,OrtMemTypeDefault); std::vector<Ort::Value> v; std::vector<const char*> n,on;
  for(auto&x:in){ n.push_back(x.c_str()); auto F=[&](float*p,std::vector<int64_t> sh){size_t c=1;for(auto k:sh)c*=k; v.push_back(Ort::Value::CreateTensor<float>(m,p,c,sh.data(),sh.size()));}; auto I=[&](int32_t*p,std::vector<int64_t> sh){ v.push_back(Ort::Value::CreateTensor<int32_t>(m,p,sh[1],sh.data(),2)); };
   if(x=="global_root_values")F(&q.Root[0][0],{1,8,5}); else if(x=="local_root_values")F(&q.Going[0][0],{1,8,4}); else if(x=="local_poses")F(&q.Pose[0][0],{1,8,267}); else if(x=="has_global_root_values")I(q.HasRoot,{1,8}); else if(x=="has_local_root_values")I(q.HasGoing,{1,8}); else if(x=="has_local_poses")I(q.HasPose,{1,8}); else if(x=="allowed_pred_num_tokens")I(q.MayLast,{1,11}); else {std::fprintf(stderr,"input? %s\n",x.c_str());std::exit(3);} }
  for(auto&x:out)on.push_back(x.c_str()); auto r=s->Run(Ort::RunOptions{},n.data(),v.data(),v.size(),on.data(),on.size());
  for(auto&t:r){ auto ti=t.GetTensorTypeAndShapeInfo(); if(ti.GetElementType()==ONNX_TENSOR_ELEMENT_DATA_TYPE_FLOAT) std::copy_n(t.GetTensorData<float>(),std::min<size_t>(ti.GetElementCount(),64*366),&an.Motion[0][0]); else an.Tokens=ti.GetElementType()==ONNX_TENSOR_ELEMENT_DATA_TYPE_INT64?(int)t.GetTensorData<int64_t>()[0]:t.GetTensorData<int32_t>()[0]; } } };
struct Queue final : PeakCore::BrickEngine { Brain&b; int delay,left=0,last=0; std::shared_ptr<PeakCore::BrickAnswer> a; Queue(Brain&x,int d):b(x),delay(d){}
 int Ask(const PeakCore::BrickAsk&q)override{ a=std::make_shared<PeakCore::BrickAnswer>(); b.solve(q,*a); left=delay; return ++last; }
 std::shared_ptr<const PeakCore::BrickAnswer> Answered(int n)override{ return n==last&&a&&--left<=0?std::exchange(a,nullptr):nullptr; } void Forget(int)override{a=nullptr;} };

/** env CAP: the file with captured movement of real people, for versions that can use one. */
#include <cstdlib>
template<class G> void LearnFrom(G& g){ if constexpr(requires(const PeakCore::Takes*t){ g.Learn(t); }){ static PeakCore::Takes c; static bool read=false; const char*n=std::getenv("CAP"); if(!n)return; if(!read){ std::ifstream f(n,std::ios::binary); std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{}); if(!c.Read(b.data(),b.size())){ std::puts("bad captures"); std::exit(1); } read=true; } g.Learn(&c); } else if(std::getenv("CAP")){ std::puts("this version learns nothing"); std::exit(1); } }
